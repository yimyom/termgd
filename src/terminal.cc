#include <format>
#include <iostream>
#include <cpp11.hpp>
#include <string>
#include <cpp11/R.hpp>
#include <cpp11/protect.hpp>
#include "unigd_impl.h"

using namespace cpp11;

// -------------------------------- 
// Terminal implementation
// -------------------------------- 

class Terminal
{
    public:
        Terminal(int devnum, const std::string& protocol, bool silent)
        {        
    std::cout << __PRETTY_FUNCTION__ << std::endl;
            m_client.start = [](void *client_data) { static_cast<Terminal *>(client_data)->device_start(); };
            m_client.close = [](void *client_data) { static_cast<Terminal *>(client_data)->device_close(); };
            m_client.state_change = [](void *client_data) { static_cast<Terminal *>(client_data)->device_state_change(); };
            m_client.info = [](void *client_data) { return ""; };
        }

        bool attach(int devnum)
        {
    std::cout << __PRETTY_FUNCTION__ << std::endl;
            if(!m_api)
            {
                m_api = termgd_ugd::api;
            }

            m_ugd_handle = m_api->device_attach(devnum, &m_client, termgd_ugd::termgd_client_id, this);
            return m_ugd_handle != nullptr;
        }

        std::string status_info()
        {
    std::cout << __PRETTY_FUNCTION__ << std::endl;
            return std::format("{}", m_api->info());
        }

        void device_start()
        {
    std::cout << __PRETTY_FUNCTION__ << std::endl;
            std::cout << "Terminal::device_start" << std::endl;;
        }

        void device_close()
        {
    std::cout << __PRETTY_FUNCTION__ << std::endl;
            std::cout << "Terminal::device_close" << std::endl;;

            if(m_api && m_ugd_handle)
                m_api->device_destroy(m_ugd_handle);

            delete this;
        }

        void device_state_change()
        {
    std::cout << __PRETTY_FUNCTION__ << std::endl;
            std::cout << "Terminal::device_state_change" << std::endl;;
            if(!m_api)
            {
                return;
            }
            const auto state = m_api->device_state(m_ugd_handle);
        }

    private:
        unigd_api_v1* m_api = nullptr;
        UNIGD_HANDLE m_ugd_handle = nullptr;
        unigd_graphics_client m_client;
};


[[cpp11::register]] bool termgd_attach(int devnum, const std::string& protocol, bool silent)
{
    std::cout << __PRETTY_FUNCTION__ << std::endl;
    return (new Terminal(devnum, protocol, silent))->attach(devnum);
}
