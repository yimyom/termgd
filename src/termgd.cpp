/*
 *  termgd: an R graphics device displaying plots in the terminal
 *
 *  The drawing code is derived from the Cairo device of R (cairoBM.c, cairoFns.c):
 *  Copyright (C) 1997--2025  R Core Team, GPL (>= 2).
 */

#include "termgd.h"
#include <cstdlib>
#include <exception>
#include <R_ext/Callbacks.h>
#include "icecream.hpp"

// ----------------------------------------------------------------
// Construction and device setup
// ----------------------------------------------------------------

termgd::termgd(int width, int height, double pointsize, int bg, int res,
               std::string aa, std::string family,
               std::string symbolfamily, std::string protocol):
    plot_width(width),
    plot_height(height),
    bg(bg),
    startps(pointsize),
    basefontfamily(std::move(family)),
    symbolfamily(std::move(symbolfamily)),
    protocol(protocol)
{
    IC();
    int res0 = (res > 0) ? res : 72;
    /* Pango's default resolution is 96 dpi */
    fontscale = res0 / 96.0;
    lwdscale = res0 / 96.0;
    ipr = 1.0 / res0;

    if(aa=="default")
        antialias = CAIRO_ANTIALIAS_DEFAULT;
    else if(aa=="none")
        antialias = CAIRO_ANTIALIAS_NONE;
    else if(aa=="gray")
        antialias = CAIRO_ANTIALIAS_GRAY;
    else if(aa=="subpixel")
        antialias = CAIRO_ANTIALIAS_SUBPIXEL;

    if(protocol=="kitty")
        gfx = std::make_unique<KittyGraphics>();
    else if(protocol=="iterm2")
        gfx = std::make_unique<ITermGraphics>();
    else if(protocol=="sixel")
        gfx = std::make_unique<SixelGraphics>();
}

termgd::~termgd()
{
    IC();
    if(!callback_name.empty())
        Rf_removeTaskCallbackByName(callback_name.c_str());
    for(auto g : groups)
        if(g != nullptr && g != null_group)
            cairo_pattern_destroy(g);
    for(auto m : masks)
        if(m != nullptr)
            cairo_pattern_destroy(m);
    for(auto c : clip_paths)
        if(c != nullptr)
            cairo_path_destroy(c);
    for(auto p : patterns)
        if(p != nullptr)
            cairo_pattern_destroy(p);
    if(null_group)
        cairo_pattern_destroy(null_group);
    if(cc)
        cairo_destroy(cc);
    if(cs)
        cairo_surface_destroy(cs);
}

bool termgd::open(pDevDesc dd)
{
    IC();
    cairo_status_t res;

    cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, plot_width, plot_height);
    res = cairo_surface_status(cs);
    if(res != CAIRO_STATUS_SUCCESS)
    {
        cpp11::warning("cairo error '%s'", cairo_status_to_string(res));
        return false;
    }
    cc = cairo_create(cs);
    res = cairo_status(cc);
    if(res != CAIRO_STATUS_SUCCESS)
    {
        cpp11::warning("cairo error '%s'", cairo_status_to_string(res));
        return false;
    }
    cairo_set_operator(cc, CAIRO_OPERATOR_OVER);
    cairo_reset_clip(cc);
    cairo_set_antialias(cc, antialias);

    null_group = cairo_pattern_create_rgb(0, 0, 0);

    dd->activate =      Bind<&termgd::activate>::call;
    dd->circle =        Bind<&termgd::circle>::call;
    dd->clip =          Bind<&termgd::clip>::call;
    dd->close =         Bind<&termgd::close>::call; 
    dd->deactivate =    Bind<&termgd::deactivate>::call;
    dd->locator =       Bind<&termgd::locator>::call;
    dd->line =          Bind<&termgd::line>::call;
    dd->metricInfo =    Bind<&termgd::metric_info>::call;
    dd->mode =          Bind<&termgd::mode>::call;
    dd->newPage =       Bind<&termgd::new_page>::call;
    dd->polygon =       Bind<&termgd::polygon>::call;
    dd->polyline =      Bind<&termgd::polyline>::call;
    dd->rect =          Bind<&termgd::rect>::call;
    dd->path =          Bind<&termgd::path>::call;
    dd->raster =        Bind<&termgd::raster>::call;
    dd->cap =           Bind<&termgd::cap>::call;
    dd->size =          Bind<&termgd::size>::call;
    dd->strWidth =      Bind<&termgd::str_width>::call;
    dd->text =          Bind<&termgd::text>::call;
    dd->onExit =        Bind<&termgd::on_exit>::call;
    dd->newFrameConfirm=Bind<&termgd::new_frame_confirm>::call;
    dd->textUTF8 =      Bind<&termgd::text>::call;
    dd->strWidthUTF8 =  Bind<&termgd::str_width>::call;
    dd->eventHelper =   Bind<&termgd::event_helper, DevArg::first>::call;
    dd->holdflush =     Bind<&termgd::hold_flush, DevArg::first>::call; 
    dd->setPattern = 	Bind<&termgd::set_pattern>::call;
    dd->releasePattern= Bind<&termgd::release_pattern>::call;
    dd->setClipPath = 	Bind<&termgd::set_clip_path>::call;
    dd->releaseClipPath=Bind<&termgd::release_clip_path>::call;
    dd->setMask = 		Bind<&termgd::set_mask>::call;
    dd->releaseMask = 	Bind<&termgd::release_mask>::call;
    dd->defineGroup = 	Bind<&termgd::define_group>::call;
    dd->useGroup = 		Bind<&termgd::use_group>::call;
    dd->releaseGroup = 	Bind<&termgd::release_group>::call;
    dd->stroke = 		Bind<&termgd::stroke>::call;
    dd->fill = 		    Bind<&termgd::fill>::call;
    dd->fillStroke = 	Bind<&termgd::fill_stroke>::call;
    dd->capabilities =  termgd::capabilities;
    dd->glyph = 		Bind<&termgd::glyph>::call;

    dd->hasTextUTF8 = TRUE;
    dd->wantSymbolUTF8 = TRUE;
    dd->useRotatedTextInContour = FALSE;
    dd->haveTransparency = 2;
    dd->haveRaster = 2;
    dd->haveTransparentBg = 2;
    dd->left = 0;
    dd->right = plot_width;
    dd->top = 0;
    dd->bottom = plot_height;
    /* rescale points to pixels */
    dd->cra[0] = 0.9 * startps / (ipr * 72.0);
    dd->cra[1] = 1.2 * startps / (ipr * 72.0);
    dd->startps = startps;
    dd->ipr[0] = dd->ipr[1] = ipr;
    dd->xCharOffset = 0.4900;
    dd->yCharOffset = 0.3333;
    dd->yLineBias = 0.2;
    dd->canClip = TRUE;
    dd->canHAdj = 2;
    dd->canChangeGamma = FALSE;
    dd->startcol = R_RGB(0, 0, 0);
    dd->startfill = bg;
    dd->startlty = LTY_SOLID;
    dd->startfont = 1;
    dd->startgamma = 1;
    dd->displayListOn = TRUE;
    dd->deviceVersion = R_GE_fontVar;

    dd->deviceSpecific = this;

    callback_name = "termgd-" + std::to_string(reinterpret_cast<uintptr_t>(this));
    Rf_addTaskCallback(termgd::C_on_task_done, this, nullptr, callback_name.c_str(), nullptr);

    return true;
}

void termgd::increase_image_id()
{
    image_id++;
}

std::tuple<int, int> termgd::get_size()
{
    return {plot_width, plot_height};
}

void termgd::display()
{
    IC();
    std::vector<uint8_t> png;
    cairo_surface_write_to_png_stream(
        cs,
        [](void* closure, const unsigned char* data, unsigned int length) -> cairo_status_t
        {
            auto* out = static_cast<std::vector<uint8_t>*>(closure);
            out->insert(out->end(), data, data + length);
            return CAIRO_STATUS_SUCCESS;
        },
        &png);

    IC(image_id);
    image_id = gfx->send_image(png, image_id);
    IC(image_id);
    gfx->display_at_cursor(image_id, 0);
    surface_has_changed = false;
}

// ---------------------------------------------------------------------------
// Device callbacks
// ---------------------------------------------------------------------------

void termgd::activate()
{
    IC();
    activated = true;
}

void termgd::close()
{
    IC();
    delete this; //static_cast<termgd*>(dd->deviceSpecific);
}

void termgd::deactivate()
{
    IC();
    activated = false;
}

/* Called by the graphics engine around every drawing operation. The surface is
   marked as changed when drawing starts; the display policy is applied when it
   ends. kitty: update the display at every change. iterm2/sixel: wait for the
   task callback, otherwise every intermediate step would end up in the terminal. */
void termgd::mode(int mode)
{
    //IC();
    //IC(mode);
    surface_has_changed = mode==0;
}

void termgd::new_page(const pGEcontext gc)
{
    IC();
    cairo_reset_clip(cc);
    Cairo_color(R_OPAQUE(gc->fill) ? gc->fill : bg);
    cairo_new_path(cc);
    cairo_paint(cc);
    surface_has_changed = false;
    image_id++;
}

void termgd::on_exit()
{
    IC();
}

Rboolean termgd::new_frame_confirm()
{
    IC();
    return TRUE;
}

void termgd::event_helper(int code)
{
    IC();
}

int termgd::hold_flush(int level)
{
    IC();

    hold_level += level;
    hold_level = std::max(hold_level, 0);
    surface_has_changed = hold_level == 0;
    IC(hold_level, level);
    return hold_level;
}

/// Called by R after every top-level task: display the finished plot
Rboolean termgd::on_task_done(SEXP expr, SEXP value, Rboolean succeeded, Rboolean visible)
{
    IC();
    IC(succeeded, visible);
    IC(activated, surface_has_changed);
    return guarded(
        [&]() -> Rboolean
        {
            if(activated and surface_has_changed)
                display();
            surface_has_changed = false;
            return TRUE;
        });
}

Rboolean termgd::C_on_task_done(SEXP expr, SEXP value, Rboolean succeeded, Rboolean visible, void* data)
{
    IC();
    return static_cast<termgd*>(data)->on_task_done(expr, value, succeeded, visible);
}

// ---------------------------------------------------------------------------
// R entry points (registered by cpp11)
// ---------------------------------------------------------------------------

[[cpp11::register]]
void termgd_open(int width, int height, double pointsize, cpp11::sexp bg, int res,
                 std::string antialias, std::string family, std::string symbolfamily,
                 std::string protocol)
{
    IC();

    R_GE_checkVersionOrDie(R_GE_version);
    R_CheckDeviceAvailable();
    int bgcolor = RGBpar(bg, 0);

    /* cpp11::stop() throws: keep exceptions inside the interrupt-suspended section and rethrow after it */
    std::exception_ptr failure;
    BEGIN_SUSPEND_INTERRUPTS
    {
        try
        {
            std::unique_ptr<DevDesc, decltype(&free)> dev(static_cast<pDevDesc>(calloc(1, sizeof(DevDesc))), free);

            if(!dev)
                cpp11::stop("unable to allocate the device");
            auto termgd_device = std::make_unique<termgd>(width, height, pointsize, bgcolor,
                                                          res, antialias, family,
                                                          symbolfamily, protocol);
            if(!termgd_device->open(dev.get()))
                cpp11::stop("unable to start device 'termgd'");

            // from here the device is owned by R, and the termgd object by the device
            pGEDevDesc gdd = GEcreateDevDesc(dev.release());
            auto raw_ptr = termgd_device.release();
            GEaddDevice2(gdd, "termgd");
        }
        catch(...)
        {
            failure = std::current_exception();
        }
    }
    END_SUSPEND_INTERRUPTS;
    if(failure)
        std::rethrow_exception(failure);
}

[[cpp11::register]] void termgd_show_plot()
{
    IC();
    pDevDesc dd = GEcurrentDevice()->dev;
    auto* current_termgd = static_cast<termgd*>(dd->deviceSpecific);
    current_termgd->increase_image_id();
    current_termgd->display();
}

[[cpp11::register]] cpp11::integers size()
{
    IC();
    pDevDesc dd = GEcurrentDevice()->dev;
    auto* current_termgd = static_cast<termgd*>(dd->deviceSpecific);

    cpp11::writable::integers out(2);
    auto size = current_termgd->get_size();
    out[0] = std::get<0>(size);
    out[1] = std::get<1>(size);

    return out;
}
