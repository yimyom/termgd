/*
 *  termgd: a terminal graphics device for R. Support kitty, sixel, iterm2 and tmux protocols
 *  Copyright (C) 2026 David Bellot <david.bellot@gmail.com>

 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.

 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.

 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <cpp11.hpp>
#include <memory>
#include <format>
#include <print>
#include <sys/ioctl.h>
#include <unigd_api.h>
#include "gfxterm/gfxterm.h"

using namespace cpp11;

namespace termgd {

// Global API pointer and client ID
unigd_api_v1 *api = nullptr;
UNIGD_CLIENT_ID client_id = 0;

namespace
{
class api_guard
{
  public:
    ~api_guard()
    {
        destroy();
    }

    void create()
    {
        if (api == nullptr)
            unigd_api_v1_create(&api);
    }
    void destroy()
    {
        if (api != nullptr)
        {
            unigd_api_v1_destroy(api);
            api = nullptr;
        }
    }
};

api_guard guard;
} // namespace


// --------------------------------
// Client implementation
// --------------------------------

class TermgdClient
{
    private:
        // unigd interface
        unigd_api_v1 *api = nullptr;
        UNIGD_HANDLE handle = nullptr;
        unigd_graphics_client client;

        std::unique_ptr<TerminalGraphics> tg;
        double width, height;
        std::string protocol;

        // State
        int prev_upid = -1;


    public:
        TermgdClient(double width = 720, double height=576, std::string protocol="auto"):
            width(width),
            height(height),
            protocol(protocol)
        {
            if(protocol=="auto")
            {
                DetectGraphics dg;
                if(dg.has_kitty())
                    protocol = "kitty";
                else if(dg.has_iterm2())
                    protocol = "iterm2";
                else
                    protocol = "sixel";
            }
            std::println("Using protocol {}", protocol);

            if(protocol=="kitty")
                tg = std::make_unique<KittyGraphics>();
            else if(protocol=="iterm2")
                tg = std::make_unique<ITermGraphics>();
            else if(protocol=="sixel")
                tg = std::make_unique<SixelGraphics>();
            else
                cpp11::stop(std::format("Error starting termgd device: {} is not a supported protocol", protocol));

            // Connect callbacks
            client.start = [](void *d)
            {
                static_cast<TermgdClient *>(d)->on_start();
            };
            client.close = [](void *d)
            {
                static_cast<TermgdClient *>(d)->on_close();
            };
            client.state_change = [](void *d)
            {
                static_cast<TermgdClient *>(d)->on_state_change();
            };
            client.info = [](void *) { return "Termgd"; };
        }

        bool attach(int devnum)
        {
            api = termgd::api;
            handle = api->device_attach(devnum,            // R device number
                                        &client,           // callback table
                                        termgd::client_id, // from register_client_id()
                                        this);             // client_data passed to callbacks
            return handle != nullptr;
        }

        void on_start()
        {
            // Called after attach succeeds.
            // Launch background work here.
        }

        void on_state_change()
        {
            auto state = api->device_state(handle);
            std::println("state change: upid={} hsize={} active={}", state.upid, state.hsize, state.active);
            if(state.upid != prev_upid)
            {
                prev_upid = state.upid;
                unigd_find_results results;
                UNIGD_FIND_HANDLE fh = api->device_plots_find(
                    handle,
                    0,   // offset: 0 = start from latest, negative = relative
                    1,  // limit: max number of results (0 = all)
                    &results);

                if(results.size == 0)
                    std::println("no plot yet");
                else
                {
                    UNIGD_PLOT_ID id = results.ids[0];
                    std::println("rendering id = {}", id);

                    unigd_renderer_info rinfo;
                    unigd_render_access render;

                    auto rinfo_h = api->renderers_find("png", &rinfo);
                    auto render_h = api->device_render_create(handle, "png", id, {width, height, 1.0}, &render);

                    if(render_h and render.buffer and render.size>0)
                    {
                        std::println("render successful --> size={}", render.size);
                        //tg->send_image();
                        //protocol->send_png_data(std::lround(width), std::lround(height), render.buffer, render.size);
                    }
                    api->device_render_destroy(render_h);
                    api->renderers_find_destroy(rinfo_h);

                    //protocol->display_image();
                }
            }
        }

        void on_close()
        {
            // Device is closing. Clean up.
            if(api && handle)
            {
                api->device_destroy(handle);
            }
            delete this;
        }
};
    

} // namespace termgd

[[cpp11::init]]
void import_unigd_api(DllInfo *dll)
{
    termgd::guard.create();
    termgd::client_id = termgd::api->register_client_id();
}

[[cpp11::register]]
bool termgd__(int devnum)
{
    return (new termgd::TermgdClient())->attach(devnum);
}

[[cpp11::register]]
std::string termgd_details_(int devnum)
{
    return std::format("devnum={}", devnum);
}
