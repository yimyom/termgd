/*
 *  gfxterm: a library to display images on the terminal with kitty, sixel, iterm2 protocols and tmux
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
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include<iostream>
#include <memory>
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
// Images protocols
// --------------------------------

using WindowSize = std::tuple<std::uint32_t, std::uint32_t>;

struct Protocol
{
    WindowSize window_size()
    {
        struct winsize sz;
        ioctl(0, TIOCGWINSZ, &sz);
        return {sz.ws_xpixel, sz.ws_ypixel};
    }

    virtual ~Protocol() = default;
    virtual void send_payload(const std::string& control, const std::string_view& payload) = 0;
    virtual void send_png_data(int width, int height, const uint8_t *data, size_t size) = 0;
    virtual void display_image() = 0;
    virtual std::string name() = 0;

    std::string wrap_for_tmux(std::string_view payload)
    {
        // Pre-allocate: worst case every byte is ESC → payload doubles.
        std::string out;
        out.reserve(payload.size() * 2 + 8);

        out += "\x1bPtmux;";
        for(char c : payload)
        {
            if(c == '\x1b')
                out += '\x1b'; // double every ESC
            out += c;
        }

        out += "\x1b\\"; // ST to close the DCS string
        return out;
    }
};

class KittyProtocol : public Protocol
{
    private:
        bool inside_tmux = (std::getenv("TMUX") != nullptr);

    public:
        void send_payload(const std::string& control, const std::string_view& payload)
        {
            std::println("control={}", control);
            std::string cmd = std::format("\033_G{};{}\033\\", control, payload);

            if(inside_tmux)
                cmd = wrap_for_tmux(cmd);
            std::cout << cmd << std::flush;
        }

        void send_png_data(int width, int height, const uint8_t *data, size_t size)
        {
            if(size)
            {
                auto b64 = base64_encode({data, size});
                auto chunks = chunk_base64_string(b64);

                for(size_t i=0; i<chunks.size(); i++)
                {
                    std::println("chunk {} size = {}", i, chunks[i].size());
                    std::string control;

                    if(i==0)
                    {
                        control += "f=100,a=T,i=42"; //PNG image
                        if(chunks.size() > 1)
                            control += ",m=1";
                    }
                    else if(i<chunks.size()-1) // intermediary chunks
                        control += "m=1";
                    else // last chunk
                        control += "m=0";

                    send_payload(control, chunks[i]);
                }

                std::println("");
                std::cout.flush();
            }
        }

        void display_image()
        {
           //send_payload("a=p,i=42", "");
        }

        std::string name() { return "kitty"; }
};

class DummyProtocol: public Protocol
{
    public:
        void send_payload(const std::string& control, const std::string_view& payload) {}
        void send_png_data(int width, int height, const uint8_t *data, size_t size) {}
        void display_image() {}
        std::string name() { return "dummy"; }
};

class ITerm2Protocol : public Protocol
{
    public:
        void send_payload(const std::string& control, const std::string_view& payload) {}
        void send_png_data(int width, int height, const uint8_t *data, size_t size) {}
        void display_image() {}
        std::string name() { return "iterm2"; }
};

class SixelProtocol : public Protocol
{
    public:
        void send_payload(const std::string& control, const std::string_view& payload) {}
        void send_png_data(int width, int height, const uint8_t *data, size_t size) {}
        void display_image() {}
        std::string name() { return "sixel"; }
};

std::unique_ptr<Protocol> find_best_protocol()
{
    auto terminal = detect_terminal_emulator();

    std::set<std::string> kitty_set = {};
    std::set<std::string> iterm2_set = {};
    std::set<std::string> sixel_set = {};

    return std::make_unique<DummyProtocol>();
}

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

        // Configuration
        std::unique_ptr<Protocol> protocol;

        // Plot parameters
        double width, height;

        // State
        int prev_upid = -1;


    public:
        TermgdClient(double width = 720, double height=576, std::string proto="kitty"):
            width(width),
            height(height)
        {
            if(proto=="kitty")
                protocol = std::make_unique<KittyProtocol>();
            else if(proto=="iterm2")
                protocol = std::make_unique<ITerm2Protocol>();
            else if(proto=="sixel")
                protocol = std::make_unique<SixelProtocol>();
            else if(proto=="auto")
                protocol = find_best_protocol();
            else
                cpp11::stop("Error starting termgd device: \"%s\" is not a supported protocol", proto);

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
                    protocol->send_png_data(std::lround(width), std::lround(height), render.buffer, render.size);
                }
                api->device_render_destroy(render_h);
                api->renderers_find_destroy(rinfo_h);

                protocol->display_image();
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
