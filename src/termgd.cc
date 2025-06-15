/*
 * termgd: a graphics device for R to display plots on terminal supporting the
 *         kitty, iTerm2 or sixel protocols
 *
 * Copyright (C) 2025 David Bellot
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef _TERMGD_CC
#define _TERMGD_CC

// C++ headers
#include <print>
#include <mutex>
#include <cstdlib>
#include <memory>
#include <iostream>
#include <format>
#include <vector>
#include <cstdlib>
#include <cairo/cairo.h>
#include <cairo/cairo-version.h>

// R headers
#include <Rcpp.h>
#include <R.h> // THe standard R headers
#include <R_ext/Rdynload.h> // to load external compiled code into R
#include <Rinternals.h> // necessary for the all R structures
using namespace Rcpp;

// Rendering headers
#define R_USE_PROTOTYPES 1 // define this before including the following
#include <R_ext/GraphicsEngine.h> // the graphics definition
#include <R_ext/GraphicsDevice.h>
#include <R_ext/eventloop.h> // For the input handlers of the event loop mechanism
#include <R_ext/Memory.h> // to manage R objects

// --------------------------------
// Cairo backend
// --------------------------------
/** Surface to render the plot to pixels before
 * sending it to the terminal
 */
class CairoSurface
{
    private:
        int width, height;
        std::unique_ptr<unsigned char[]> data = nullptr;
        cairo_surface_t* surface = nullptr;
        cairo_t* context = nullptr;

    public:
        CairoSurface(int width, int height): width(width), height(height)
        {
            // Create buffer and surface
            auto stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, width);
            const size_t buffer_size = stride*height;
            data = std::make_unique<unsigned char[]>(buffer_size);
            surface = cairo_image_surface_create_for_data(data.get(),
                    CAIRO_FORMAT_ARGB32, width, height, stride);
            context = cairo_create(surface);
            cairo_set_source_rgb(context,1,1,1); // set opaque white by default 
            cairo_paint(context);
        }

        ~CairoSurface()
        {
            if(context)
                cairo_destroy(context);
            if(surface)
                cairo_surface_destroy(surface);
        }

        /*
        void write_to_png(const std::string& file)
        {
            cairo_surface_write_to_png(surface, file.c_str());
        }
        */
};

class Plot
{
    public:
        Plot(pGEcontext gc, pDevDesc dd)
        {
            surface = std::make_unique<CairoSurface>(int(std::ceil(dd->right)), int(std::ceil(dd->bottom)));
        }

    private:
        std::unique_ptr<CairoSurface> surface;
};

// --------------------------------
// Main Cairo surface storage
// --------------------------------
class Singleton
{
    private:
        static Singleton* instance;
        static std::once_flag flag;
        std::vector<Plot> plots;

        Singleton() {}
        Singleton(const Singleton&) = delete;
        Singleton& operator=(const Singleton&) = delete;

    public:
        static Singleton* get_instance()
        {
            call_once(flag, []() { instance = new Singleton(); });
            return instance;
        }

        std::vector<Plot>& get_plots()
        {
            return plots;
        }

        static void destroy()
        {
            delete instance;
            instance = nullptr;
        }
};

Singleton* Singleton::instance = nullptr;
std::once_flag Singleton::flag;


// --------------------------------
// Device and plot management
// --------------------------------
static void termgd_activate(pDevDesc dd)
{
    // Create storage
    auto ptr = Singleton::get_instance();

    if(!ptr)
        throw "Error activating termgd: cannot instantiate main data storage";
    else
    {
        // Convert to Cairo points
        dd->right = dd->right*72;
        dd->bottom = dd->bottom*72;
    }
}

static void termgd_new_page(const pGEcontext gc, pDevDesc dd)
{
    auto ptr = Singleton::get_instance();
    if(ptr)
    {
        auto& plots = ptr->get_plots();
        plots.emplace_back(gc, dd);
    }
    else
        throw "Error: main data storage is corrupted";
}

static void termgd_deactivate(pDevDesc dd)
{
    Singleton::destroy();
}

static void termgd_close(pDevDesc dd)
{
    std::println("close");
}


// --------------------------------
// --------------------------------
static void termgd_circle(double x, double y, double r, const pGEcontext gc, pDevDesc dd)
{
    std::cout << std::format("circle x={} y={} r={} gc={} dd={}", x,y,r, (void*) gc, (void*) dd) << std::endl;;
}

static void termgd_clip(double x0, double x1, double y0, double y1, pDevDesc dd)
{
    std::println("clip");
}

static Rboolean termgd_locator(double *x, double *y, pDevDesc dd)
{
    std::println("locator");
    return Rboolean::TRUE;
}

static void termgd_line(double x1, double y1, double x2, double y2, const pGEcontext gc, pDevDesc dd)
{
    std::cout << std::format("line x1={} y1={} x2={} y2={} gc={} dd={}", x1,y1,x2,y2, (void*) gc, (void*) dd) << std::endl;
}

static void termgd_metric_info(int c, const pGEcontext gc,
			   double* ascent, double* descent,
			   double* width, pDevDesc dd)
{
    *ascent = 1.0;
    *descent = 1.0;
    *width = 1.0;
    std::println("metric_info");
}

static void termgd_mode(int mode, pDevDesc dd)
{
    std::cout << std::format("mode={} dd={}",mode,  (void*) dd) << std::endl;
}

static void termgd_path(double* x, double* y, int npoly, int *nper,
              Rboolean winding, const pGEcontext gc, pDevDesc dd)
{
    std::println("path");
}

static void termgd_polygon(int n, double *x, double *y,
			const pGEcontext gc, pDevDesc dd)
{
    std::println("polygon");
}

static void termgd_polyline(int n, double *x, double *y,
			 const pGEcontext gc, pDevDesc dd)
{
    std::println("polyline");
}

static void termgd_rect(double x0, double y0, double x1, double y1,
		     const pGEcontext gc, pDevDesc dd)
{
    std::println("rect");
}

static void termgd_raster(unsigned int *raster, int w, int h,
                       double x, double y, double width, double height,
                       double rot, Rboolean interpolate,
                       const pGEcontext gc, pDevDesc dd)
{
    std::println("raster");
}

static SEXP termgd_cap(pDevDesc dd)
{
    std::println("cap");
    return R_NilValue;
}

static void termgd_size(double *left, double *right,
		     double *bottom, double *top,
		     pDevDesc dd)
{
    std::println("size");
}

static double termgd_str_width(const char *str, const pGEcontext gc, pDevDesc dd)
{
    std::println("str_width");
    return 0;
}

static void termgd_text(double x, double y, const char *str,
		     double rot, double hadj,
		     const pGEcontext gc, pDevDesc dd)
{
    std::println("text");
}

static void termgd_event_helper(pDevDesc dd, int code)
{
    std::println("event_helper");
}

static SEXP termgd_set_pattern(SEXP pattern, pDevDesc dd)
{
    std::println("set_pattern");
    return R_NilValue;
}

static void termgd_release_pattern(SEXP ref, pDevDesc dd)
{
    std::println("release_pattern");
}

static SEXP termgd_set_clip_path(SEXP path, SEXP ref, pDevDesc dd)
{
    std::println("set_clip_path");
    return R_NilValue;
}

static void termgd_release_clip_path(SEXP ref, pDevDesc dd)
{
    std::println("release_clip_path");
}

static SEXP termgd_set_mask(SEXP path, SEXP ref, pDevDesc dd)
{
    std::println("set_mask");
    return R_NilValue;
}

static void termgd_release_mask(SEXP ref, pDevDesc dd)
{
    std::println("release_mask");
}

// --------------------------------
// Main interface with R
// --------------------------------

//' Start a graphics device in the terminal
//'
//' @param terminal graphic protocol. One of: 'kitty', 'iterm2', 'sixel'. Default is 'kitty'
//' @param width: width in inches. Default is 7 inches
//' @param height: height in inches. Default is 7 inches
//' @param pointsize: font pointsize. Default is 12
//' @export
// [[Rcpp::export]]
void termgd(int width=7, int height=7, int pointsize=12, std::string protocol="kitty")
{
    if(protocol != "kitty" && protocol != "iterm2" && protocol != "sixel")
        stop("Invalid protocol. Valid options: 'kitty', 'iterm2', 'sixel'.");

    pDevDesc dev = NULL;
    pGEDevDesc dd;

    R_GE_checkVersionOrDie(R_GE_version);
    R_CheckDeviceAvailable();
    BEGIN_SUSPEND_INTERRUPTS
    {
        dev = (pDevDesc) calloc(1, sizeof(DevDesc));
        if(dev)
        {
            // Init structure
            dev->startfill = R_RGB(1,1,1);
            dev->startcol = R_RGB(0,0,0);
            dev->startps = 12;
            dev->startlty = 0;
            dev->startfont = 1;
            dev->startgamma = 1;

            // Add callbacks
            dev->activate		= termgd_activate;
            dev->deactivate		= termgd_deactivate;
            dev->close	    	= termgd_close;
            dev->clip		    = termgd_clip;
            dev->size		    = termgd_size;
            dev->newPage		= termgd_new_page;
            dev->line	    	= termgd_line;
            dev->text	    	= termgd_text;
            dev->strWidth		= termgd_str_width;
            dev->rect		    = termgd_rect;
            dev->circle		    = termgd_circle;
            dev->polygon		= termgd_polygon;
            dev->polyline		= termgd_polyline;
            dev->path		    = termgd_path;
            dev->mode		    = termgd_mode;
            dev->metricInfo		= termgd_metric_info;
            dev->cap	    	= termgd_cap;
            dev->raster	    	= termgd_raster;
#if R_GE_version >= 13
            dev->setPattern     = termgd_set_pattern;
            dev->releasePattern = termgd_release_pattern;
            dev->setClipPath    = termgd_set_clip_path;
            dev->releaseClipPath= termgd_release_clip_path;
            dev->setMask        = termgd_set_mask;
            dev->releaseMask    = termgd_release_mask;
#endif
            // UTF-8 support
			dev->wantSymbolUTF8 = (Rboolean) 1;
			dev->hasTextUTF8    = (Rboolean) 1;
			dev->textUTF8       = termgd_text;
			dev->strWidthUTF8   = termgd_str_width;

            // Screen Dimensions in pts
			dev->left = 0.0;
			dev->top = 0.0;
			dev->right = 7.0; // 7 inches
			dev->bottom = 7.0; // 7 inches

            // Magic constants copied from other graphics devices
            // nominal character sizes in pts
			dev->cra[0] = 0.9 * 12;
			dev->cra[1] = 1.2 * 12;
            // character alignment offsets
			dev->xCharOffset = 0.4900;
			dev->yCharOffset = 0.3333;
			dev->yLineBias = 0.2;
            // inches per pt
			dev->ipr[0] = 1.0 / 72.0;
			dev->ipr[1] = 1.0 / 72.0;

            // Capabilities
			dev->canClip = TRUE;
			dev->canHAdj = 2;
			dev->canChangeGamma = FALSE;
			dev->displayListOn = FALSE;
			dev->haveTransparency = 2;
			dev->haveTransparentBg = 2;

#if R_GE_version >= 13
            dev->deviceVersion = R_GE_definitions;
#endif
            // Add extra GE data to it
            pGEDevDesc dd = GEcreateDevDesc(dev);
            GEaddDevice2(dd, "termgd");
            GEinitDisplayList(dd);
        }
        else
            Rf_error("void device failed to open");
    }
    END_SUSPEND_INTERRUPTS;
}
        
#endif
