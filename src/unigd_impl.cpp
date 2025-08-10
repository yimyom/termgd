#include <iostream>
#include <cpp11/R.hpp>
#include <cpp11/protect.hpp>
#include "unigd_api.h"
#include "unigd_impl.h"

namespace termgd_ugd
{
unigd_api_v1* api = nullptr;
UNIGD_CLIENT_ID termgd_client_id = 0;

namespace
{

class unigd_api_guard
{
  public:
    ~unigd_api_guard()
    {
        std::cout << __PRETTY_FUNCTION__ << std::endl;
        destroy();
    }

    void create()
    {
        std::cout << __PRETTY_FUNCTION__ << std::endl;
        if(api == nullptr)
        unigd_api_v1_create(&api);
    }

    void destroy()
    {
        std::cout << __PRETTY_FUNCTION__ << std::endl;
        if(api != nullptr)
        {
            unigd_api_v1_destroy(api);
            api = nullptr;
        }
    }
};

unigd_api_guard api_guard;

} // namespace

}

[[cpp11::init]] void import_unigd_api(DllInfo* dll)
{
        std::cout << __PRETTY_FUNCTION__ << std::endl;
    termgd_ugd::api_guard.create();
    termgd_ugd::termgd_client_id = termgd_ugd::api->register_client_id();
}
