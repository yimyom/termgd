#include <cstdint>
#include <format>
#include <stdexcept>
#include <tuple>
#include <vector>

#include <cairo/cairo.h>
#include <cpp11.hpp>

#include <R.h>
#include <Rversion.h>
#define USE_RINTERNALS 1
#include <Rinternals.h>

#include <R_ext/GraphicsEngine.h>
#include <R_ext/GraphicsDevice.h>
#include <R_ext/Print.h>
#include <R_ext/Rdynload.h>
#include <R_ext/Visibility.h>

#include "property.h"

#if USE_CAIRO_FT
#include <cairo-ft.h>
#include FT_TRUETYPE_IDS_H
#include <fontconfig/fontconfig.h>
#endif

#define CAIROGD_MAX_GE_VERSION 16 /* Highest GE version we support */

class CairoImageRenderer
{
public:
    CairoImageRenderer(int width = 800, int height = 600, double dpi = 72.0, uint32_t bgColor = 0xFFFFFFFF)
        : width_(width), height_(height), dpi_(dpi)
    {
        if(width <= 0 || height <= 0)
            throw std::invalid_argument("Width and height must be positive");
        create_surface();
        set_background(bgColor);
    }

    ~CairoImageRenderer()
    {
        destroySurface();
    }

    CairoImageRenderer(CairoImageRenderer&& other) noexcept
        : width_(other.width_), height_(other.height_), stride_(other.stride_), dpi_(other.dpi_),
          surface_(other.surface_), ctx_(other.ctx_)
    {
        other.surface_ = nullptr;
        other.ctx_ = nullptr;
    }

    CairoImageRenderer& operator=(CairoImageRenderer&& other) noexcept
    {
        if(this != &other)
        {
            destroySurface();
            width_ = other.width_;
            height_ = other.height_;
            stride_ = other.stride_;
            dpi_ = other.dpi_;
            surface_ = other.surface_;
            ctx_ = other.ctx_;
            other.surface_ = nullptr;
            other.ctx_ = nullptr;
        }
        return *this;
    }

    CairoImageRenderer(const CairoImageRenderer&) = delete;
    CairoImageRenderer& operator=(const CairoImageRenderer&) = delete;

    cairo_t* context() const
    {
        return ctx_;
    }

    void flush()
    {
        if(surface_)
            cairo_surface_flush(surface_);
    }

    // Recreates the surface and context with new dimensions.
    // Existing drawing is lost (clear to background).
    void resize(int newWidth, int newHeight)
    {
        if(newWidth == width_ && newHeight == height_)
            return;
        destroySurface();
        width_ = newWidth;
        height_ = newHeight;
        create_surface();
        set_background(0xFFFFFFFF); // default white, or keep previous? we reset.
    }

    // Raw RGBA buffer (pre‑multiplied alpha), read‑only
    const unsigned char* rgba_buffer() const
    {
        return (surface_ ? cairo_image_surface_get_data(surface_) : nullptr);
    }

    unsigned char* rgba_buffer() // writable (use with care)
    {
        return (surface_ ? cairo_image_surface_get_data(surface_) : nullptr);
    }
    //
    int stride() const
    {
        return stride_;
    }
    int width() const
    {
        return width_;
    }
    int height() const
    {
        return height_;
    }
    double dpi() const
    {
        return dpi_;
    }

    // In‑memory PNG (vector of bytes)
    std::vector<uint8_t> png_buffer() const
    {
        std::vector<uint8_t> pngData;
        cairo_surface_write_to_png_stream(
            surface_,
            [](void* closure, const unsigned char* data, unsigned int length) -> cairo_status_t {
                auto& vec = *static_cast<std::vector<uint8_t>*>(closure);
                vec.insert(vec.end(), data, data + length);
                return CAIRO_STATUS_SUCCESS;
            },
            const_cast<void*>(static_cast<const void*>(&pngData)));
        return pngData;
    }

    // Background colour (overwrites entire surface)
    void set_background(uint32_t color)
    {
        if(ctx_)
        {
            cairo_save(ctx_);
            cairo_set_operator(ctx_, CAIRO_OPERATOR_SOURCE);

            double r = (color & 0xFF) / 255.0;
            double g = ((color >> 8) & 0xFF) / 255.0;
            double b = ((color >> 16) & 0xFF) / 255.0;
            double a = ((color >> 24) & 0xFF) / 255.0;
            cairo_set_source_rgba(ctx_, r, g, b, a);
            cairo_paint(ctx_);
            cairo_restore(ctx_);
        }
    }

private:
    void create_surface() // called by constructor and resize
    {
        stride_ = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, width_);
        surface_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width_, height_);
        if(cairo_surface_status(surface_) != CAIRO_STATUS_SUCCESS)
            throw std::runtime_error("Failed to create Cairo surface");
        ctx_ = cairo_create(surface_);
        if(cairo_status(ctx_) != CAIRO_STATUS_SUCCESS)
            throw std::runtime_error("Failed to create Cairo context");
    }

    void destroySurface()
    {
        if(ctx_)
        {
            cairo_destroy(ctx_);
            ctx_ = nullptr;
        }
        if(surface_)
        {
            cairo_surface_destroy(surface_);
            surface_ = nullptr;
        }
    }

    int width_, height_, stride_;
    double dpi_;
    cairo_surface_t* surface_ = nullptr;
    cairo_t* ctx_ = nullptr;
};

// -------------------------------------------------------------------
// Implementation
// -------------------------------------------------------------------

using RendererArgs = std::tuple<int, int, double, uint32_t>;

class CairoGD
{
public:
    CairoGD(RendererArgs args):
        cex(0.0), lty(0), lwd(0.0), col(0), fill_(0), canvas(0),
        fontface(-1), fontsize(-1), basefontface(1), basefontsize(0),
        renderer(std::get<0>(args), std::get<1>(args), std::get<2>(args), std::get<3>(args)),
        bg(std::get<3>(args)), gamma(1.0), dpix(0.0), dpiy(0.0),
        asp(1.0), fontscale(1.0), gd_fill(0), gd_draw(0), gd_ftsize(0.0),
        gd_ftm_ascent(0.0), gd_ftm_descent(0.0), gd_ftm_width(0.0), gd_ftm_char(0),
        npages(-1), holdlevel(0), lwdscale(1.0), antialias(CAIRO_ANTIALIAS_DEFAULT),
        nullGroup(nullptr), currentMask(-1), currentGroup(-1), appending(0)
    {
    }

    ~CairoGD()
    {
        // Clean all patterns
        for(auto* p : patterns)
            if(p)
                cairo_pattern_destroy(p);

        // Clean all clipping paths
        for(auto* cp : clippaths)
            if(cp)
                cairo_path_destroy(cp);

        // Clean all masks
        for(auto* m : masks)
            if(m)
                cairo_pattern_destroy(m);

        // Clean groups, but skip nullGroup
        for(auto* g : groups)
            if(g && g != nullGroup)
                cairo_pattern_destroy(g);

        if(nullGroup)
            cairo_pattern_destroy(nullGroup);
    }

    // no copying (but movable if needed)
    CairoGD(const CairoGD&) = delete;
    CairoGD& operator=(const CairoGD&) = delete;
    CairoGD(CairoGD&&) = delete;
    CairoGD& operator=(CairoGD&&) = delete;

public:
    void activate(DevDesc* dd);
    void circle(double x, double y, double r, R_GE_gcontext* gc, DevDesc* dd);
    void clip(double x0, double x1, double y0, double y1, DevDesc* dd);
    void close(DevDesc* dd);
    void deactivate(DevDesc* dd);
    Rboolean locator(double* x, double* y, DevDesc* dd);
    void line(double x1, double y1, double x2, double y2, R_GE_gcontext* gc, DevDesc* dd);
    void metric_info(int c, R_GE_gcontext* gc, double* ascent, double* descent, double* width, DevDesc* dd);
    void mode(int mode, DevDesc* dd);
    void new_page(R_GE_gcontext* gc, DevDesc* dd);
    void path(double* x, double* y, int npoly, int* nper, Rboolean winding, R_GE_gcontext* gc, DevDesc* dd);
    void polygon(int n, double* x, double* y, R_GE_gcontext* gc, DevDesc* dd);
    void polyline(int n, double* x, double* y, R_GE_gcontext* gc, DevDesc* dd);
    void rect(double x0, double y0, double x1, double y1, R_GE_gcontext* gc, DevDesc* dd);
    void size(double* left, double* right, double* bottom, double* top, DevDesc* dd);
    double str_width_native(const char* str, R_GE_gcontext* gc, DevDesc* dd);
    double str_width_UTF8(const char* str, R_GE_gcontext* gc, DevDesc* dd);
    void text_native(double x, double y, const char* str, double rot, double hadj, R_GE_gcontext* gc, DevDesc* dd);
    void text_UTF8(double x, double y, const char* str, double rot, double hadj, R_GE_gcontext* gc, DevDesc* dd);
    void raster(unsigned int* raster, int w, int h, double x, double y, double width, double height, double rot,
                Rboolean interpolate, R_GE_gcontext* gc, DevDesc* dd);
    SEXP cap(DevDesc* dd);
    int hold_flush(DevDesc* dd, int level);
    SEXP set_pattern(SEXP pattern, pDevDesc dd);
    void release_pattern(SEXP ref, pDevDesc dd);
    SEXP set_clip_path(SEXP path, SEXP ref, pDevDesc dd);
    void release_clip_path(SEXP ref, pDevDesc dd);
    SEXP set_mask(SEXP path, SEXP ref, pDevDesc dd);
    void release_mask(SEXP ref, pDevDesc dd);
    SEXP capabilities(SEXP capabilities);
    void glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int col, double rot, pDevDesc dd);

    SEXP defineGroup(SEXP source, int op, SEXP destination, DevDesc *dd);
    void useGroup(SEXP ref, SEXP trans, DevDesc *dd);
    void releaseGroup(SEXP ref, DevDesc *dd);
    void stroke(SEXP path, const pGEcontext gc, DevDesc *dd);
    void fill(SEXP path, int rule, const pGEcontext gc, DevDesc *dd);
    void fillStroke(SEXP path, int rule, const pGEcontext gc, DevDesc *dd);

public:
    property<double> cex; // Character expansion
    property<int> lty;    // Line type
    property<double> lwd;
    property<int> col; // Color
    property<int> fill_;
    property<int> canvas;       // Canvas
    property<int> fontface;     // Typeface
    property<int> fontsize;     // Size in points
    property<int> basefontface; // Typeface
    property<int> basefontsize; // Size in points

    CairoImageRenderer renderer;

protected:
    int bg;       // bg
    double gamma; // gamma
    double dpix, dpiy, asp;
    double fontscale; // scaling of fonts due to DPI change

    int gd_fill, gd_draw; // current GD colors
    double gd_ftsize, gd_ftm_ascent, gd_ftm_descent, gd_ftm_width;
    int gd_ftm_char; // cached font metric character

    int npages; // page counter
    int holdlevel;

    // coreutils (patterns, masks, groups, etc.)
    double lwdscale;
    cairo_antialias_t antialias;
    std::vector<cairo_pattern_t*> patterns;
    std::vector<cairo_path_t*> clippaths;
    std::vector<cairo_pattern_t*> masks;
    std::vector<cairo_pattern_t*> groups;
    cairo_pattern_t* nullGroup;
    int currentMask;
    int currentGroup;
    int appending;
};

void CairoGD::activate(DevDesc* dd)
{
}

void CairoGD::circle(double x, double y, double r, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::clip(double x0, double x1, double y0, double y1, DevDesc* dd)
{
}

void CairoGD::close(DevDesc* dd)
{
    dd->deviceSpecific = nullptr;
    delete this;
}

void CairoGD::deactivate(DevDesc* dd)
{
}

Rboolean CairoGD::locator(double* x, double* y, DevDesc* dd)
{
    return FALSE;
}

void CairoGD::line(double x1, double y1, double x2, double y2, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::metric_info(int c, R_GE_gcontext* gc, double* ascent, double* descent, double* width, DevDesc* dd)
{
    *ascent = *descent = *width = 0.0;
}

void CairoGD::mode(int mode, DevDesc* dd)
{
}

void CairoGD::new_page(R_GE_gcontext* gc, DevDesc* dd)
{
    bg = gc->fill;
    renderer.set_background(static_cast<uint32_t>(bg));
    npages++;
}

void CairoGD::path(double* x, double* y, int npoly, int* nper, Rboolean winding, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::polygon(int n, double* x, double* y, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::polyline(int n, double* x, double* y, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::rect(double x0, double y0, double x1, double y1, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::size(double* left, double* right, double* bottom, double* top, DevDesc* dd)
{
    *left = dd->left;
    *right = dd->right;
    *bottom = dd->bottom;
    *top = dd->top;
}

double CairoGD::str_width_native(const char* str, R_GE_gcontext* gc, DevDesc* dd)
{
    return 0.0;
}

double CairoGD::str_width_UTF8(const char* str, R_GE_gcontext* gc, DevDesc* dd)
{
    return 0.0;
}

void CairoGD::text_native(double x, double y, const char* str, double rot, double hadj, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::text_UTF8(double x, double y, const char* str, double rot, double hadj, R_GE_gcontext* gc, DevDesc* dd)
{
}

void CairoGD::raster(unsigned int* raster, int w, int h, double x, double y, double width, double height, double rot,
                     Rboolean interpolate, R_GE_gcontext* gc, DevDesc* dd)
{
}

SEXP CairoGD::cap(DevDesc* dd)
{
    return R_NilValue;
}

int CairoGD::hold_flush(DevDesc* dd, int level)
{
    holdlevel += level;
    if(holdlevel <= 0)
    {
        holdlevel = 0;
        renderer.flush();
    }
    return holdlevel;
}

SEXP CairoGD::set_pattern(SEXP pattern, pDevDesc dd)
{
    return R_NilValue;
}

void CairoGD::release_pattern(SEXP ref, pDevDesc dd)
{
}

SEXP CairoGD::set_clip_path(SEXP path, SEXP ref, pDevDesc dd)
{
    return R_NilValue;
}

void CairoGD::release_clip_path(SEXP ref, pDevDesc dd)
{
}

SEXP CairoGD::set_mask(SEXP path, SEXP ref, pDevDesc dd)
{
    return R_NilValue;
}

void CairoGD::release_mask(SEXP ref, pDevDesc dd)
{
}

SEXP CairoGD::capabilities(SEXP capabilities)
{
    return R_NilValue;
}

void CairoGD::glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int col, double rot, pDevDesc dd)
{
}

SEXP CairoGD::defineGroup(SEXP source, int op, SEXP destination, DevDesc *dd)
{
    return R_NilValue;
}

void CairoGD::useGroup(SEXP ref, SEXP trans, DevDesc *dd)
{
}

void CairoGD::releaseGroup(SEXP ref, DevDesc *dd)
{
}

void CairoGD::stroke(SEXP path, const pGEcontext gc, DevDesc *dd)
{
}

void CairoGD::fill(SEXP path, int rule, const pGEcontext gc, DevDesc *dd)
{
}

void CairoGD::fillStroke(SEXP path, int rule, const pGEcontext gc, DevDesc *dd)
{
}


extern "C"
{
    static void CairoGD_Activate(DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->activate(dd);
    }

    static void CairoGD_Circle(double x, double y, double r, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->circle(x, y, r, gc, dd);
    }

    static void CairoGD_Clip(double x0, double x1, double y0, double y1, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->clip(x0, x1, y0, y1, dd);
    }

    static void CairoGD_Close(DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->close(dd);
    }

    static void CairoGD_Deactivate(DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->deactivate(dd);
    }

    static Rboolean CairoGD_Locator(double* x, double* y, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->locator(x, y, dd);
    }

    static void CairoGD_Line(double x1, double y1, double x2, double y2, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->line(x1, y1, x2, y2, gc, dd);
    }

    static void CairoGD_MetricInfo(int c, R_GE_gcontext* gc, double* ascent, double* descent, double* width,
                                   DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->metric_info(c, gc, ascent, descent, width, dd);
    }

    static void CairoGD_Mode(int mode, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->mode(mode, dd);
    }

    static void CairoGD_NewPage(R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->new_page(gc, dd);
    }

    static void CairoGD_Path(double* x, double* y, int npoly, int* nper, Rboolean winding, R_GE_gcontext* gc,
                             DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->path(x, y, npoly, nper, winding, gc, dd);
    }

    static void CairoGD_Polygon(int n, double* x, double* y, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->polygon(n, x, y, gc, dd);
    }

    static void CairoGD_Polyline(int n, double* x, double* y, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->polyline(n, x, y, gc, dd);
    }

    static void CairoGD_Rect(double x0, double y0, double x1, double y1, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->rect(x0, y0, x1, y1, gc, dd);
    }

    static void CairoGD_Size(double* left, double* right, double* bottom, double* top, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->size(left, right, bottom, top, dd);
    }

    static double CairoGD_StrWidthNative(const char* str, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->str_width_native(str, gc, dd);
    }

    static double CairoGD_StrWidthUTF8(const char* str, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->str_width_UTF8(str, gc, dd);
    }

    static void CairoGD_TextNative(double x, double y, const char* str, double rot, double hadj, R_GE_gcontext* gc,
                                   DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->text_native(x, y, str, rot, hadj, gc, dd);
    }

    static void CairoGD_TextUTF8(double x, double y, const char* str, double rot, double hadj, R_GE_gcontext* gc,
                                 DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->text_UTF8(x, y, str, rot, hadj, gc, dd);
    }

    static void CairoGD_Raster(unsigned int* raster, int w, int h, double x, double y, double width, double height,
                               double rot, Rboolean interpolate, R_GE_gcontext* gc, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->raster(raster, w, h, x, y, width, height, rot, interpolate, gc, dd);
    }

    static SEXP CairoGD_Cap(DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->cap(dd);
    }

    static int CairoGD_HoldFlush(DevDesc* dd, int level)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->hold_flush(dd, level);
    }

    static SEXP CairoGD_setPattern(SEXP pattern, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->set_pattern(pattern, dd);
    }

    static void CairoGD_releasePattern(SEXP ref, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->release_pattern(ref, dd);
    }

    static SEXP CairoGD_setClipPath(SEXP path, SEXP ref, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->set_clip_path(path, ref, dd);
    }

    static void CairoGD_releaseClipPath(SEXP ref, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->release_clip_path(ref, dd);
    }

    static SEXP CairoGD_setMask(SEXP path, SEXP ref, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        return device->set_mask(path, ref, dd);
    }

    static void CairoGD_releaseMask(SEXP ref, DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->release_mask(ref, dd);
    }

    static SEXP CairoGD_defineGroup(SEXP source, int op, SEXP destination, DevDesc* dd)
    {
        return R_NilValue;
    }

    static void CairoGD_useGroup(SEXP ref, SEXP trans, DevDesc* dd)
    {
    }

    static void CairoGD_releaseGroup(SEXP ref, DevDesc* dd)
    {
    }

    static void CairoGD_stroke(SEXP path, const pGEcontext gc, DevDesc* dd)
    {
    }

    static void CairoGD_fill(SEXP path, int rule, const pGEcontext gc, DevDesc* dd)
    {
    }

    static void CairoGD_fillStroke(SEXP path, int rule, const pGEcontext gc, DevDesc* dd)
    {
    }

    static SEXP CairoGD_Capabilities(SEXP capabilities)
    {
        return capabilities;
    }

    /* GE 16 glyph API (R 4.3.0) */
    static void CairoGD_Glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int col, double rot,
                              DevDesc* dd)
    {
        auto* device = static_cast<CairoGD*>(dd->deviceSpecific);
        device->glyph(n, glyphs, x, y, font, size, col, rot, dd);
    }
} // extern "C"

// --------------------------------
// R API
// --------------------------------

void cairo_setup_functions(DevDesc* dd)
{
    dd->close = CairoGD_Close;
    dd->activate = CairoGD_Activate;
    dd->deactivate = CairoGD_Deactivate;
    dd->size = CairoGD_Size;
    dd->newPage = CairoGD_NewPage;
    dd->clip = CairoGD_Clip;
    dd->strWidth = CairoGD_StrWidthNative;
    dd->text = CairoGD_TextNative;
    dd->rect = CairoGD_Rect;
    dd->circle = CairoGD_Circle;
    dd->line = CairoGD_Line;
    dd->polyline = CairoGD_Polyline;
    dd->polygon = CairoGD_Polygon;
    dd->locator = CairoGD_Locator;
    dd->mode = CairoGD_Mode;
    dd->metricInfo = CairoGD_MetricInfo;
#if R_GE_version >= 4
    dd->hasTextUTF8 = TRUE;
    dd->strWidthUTF8 = CairoGD_StrWidthUTF8;
    dd->textUTF8 = CairoGD_TextUTF8;
    dd->wantSymbolUTF8 = TRUE;
#if R_GE_version >= 6
    dd->raster = CairoGD_Raster;
    dd->cap = CairoGD_Cap;
#if R_GE_version >= 8
    dd->path = CairoGD_Path;
#if R_GE_version >= 9
    dd->holdflush = CairoGD_HoldFlush;
#if R_GE_version >= 13
    dd->setPattern = CairoGD_setPattern;
    dd->releasePattern = CairoGD_releasePattern;
    dd->setClipPath = CairoGD_setClipPath;
    dd->releaseClipPath = CairoGD_releaseClipPath;
    dd->setMask = CairoGD_setMask;
    dd->releaseMask = CairoGD_releaseMask;
/* 14 = deviceClip */
#if R_GE_version >= 15
    dd->defineGroup = CairoGD_defineGroup;
    dd->useGroup = CairoGD_useGroup;
    dd->releaseGroup = CairoGD_releaseGroup;
    dd->stroke = CairoGD_stroke;
    dd->fill = CairoGD_fill;
    dd->fillStroke = CairoGD_fillStroke;
    dd->capabilities = CairoGD_Capabilities;
#if R_GE_version >= 16
    /* NOTE: caps must be set from 14 on or else R segfaults */
    dd->glyph = CairoGD_Glyph;
#endif
#endif
#endif
#endif
#endif
#endif
#endif
}

[[cpp11::register]]
int cairo_create_new_device(const std::string& devname, const std::string& type, double width, double height,
                            double point_size, int bgcolor, int canvas, double umul, double dpi, SEXP aux)
{
    // Retrieve and prepare parameters
    if(type != "png" && type != "raster")
        cpp11::stop(std::format("Unsupported type {}. Use 'png' or 'memory'", type));

    // Convert width/height to integer pixels (CairoImageRenderer expects pixels)
    int w_px = static_cast<int>(width + 0.5);
    int h_px = static_cast<int>(height + 0.5);
    if(w_px <= 0 || h_px <= 0)
        cpp11::stop("Width and height must be positive");

    // rcolor bg_rcolor = Rf_RGBpar(cpp11::as_sexp(bgcolor), 0);
    // rcolor canvas_rcolor = Rf_RGBpar(cpp11::as_sexp(canvas), 0);

    // 1. Check that a device slot is available
    R_GE_checkVersionOrDie(R_GE_version);
    R_CheckDeviceAvailable();

    // 2. Build and initialise the device
    auto dd_owner = std::unique_ptr<DevDesc>(new DevDesc{});
    // `new` is necessary for delete this in CairoGD::close()
    // https://isocpp.org/wiki/faq/freestore-mgmt#delete-this
    auto gd_owner = std::unique_ptr<CairoGD>(new CairoGD({w_px, h_px, dpi, static_cast<uint32_t>(bgcolor)}));
    DevDesc* dd = dd_owner.get();

    BEGIN_SUSPEND_INTERRUPTS
    {
        // 3. Fill dd with the device's callbacks and settings
        cairo_setup_functions(dd);

        // Set device dimensions
        dd->left = dd->clipLeft = 0;
        dd->right = dd->clipRight = w_px;
        dd->top = dd->clipTop = 0;
        dd->bottom = dd->clipBottom = h_px;

        // Nominal character sizes in pixels
        dd->cra[0] = 0.9 * point_size * dpi / 72.0; // approximate
        dd->cra[1] = 1.2 * point_size * dpi / 72.0;
        //dd->fontscale = dpi / 72.0;

        // Character Addressing Offsets
        // These are used to plot a single plotting character
        // so that it is exactly over the plotting point

        dd->xCharOffset = 0.4900;
        dd->yCharOffset = 0.3333;
        dd->yLineBias = 0.1;

        // Set other device properties (ipr, cra, etc.) – similar to original
        dd->ipr[0] = 1.0 / dpi;
        dd->ipr[1] = 1.0 / dpi;
        dd->startps = point_size;
        dd->startcol = R_RGB(0, 0, 0);
        dd->startfill = R_RGB(255, 255, 255);
        dd->startgamma = 1.0;
        dd->startlwd = 1.0;

        // Device capabilities
#if R_GE_version < 4
        dd->canResizePlot = TRUE; /* opt */
        dd->canChangeFont = TRUE;
        dd->canRotateText = TRUE;
        dd->canResizeText = TRUE;
#endif
        dd->startlty = LTY_SOLID;
        dd->startfont = 1;

        // set default behavior - backends should change it where they diverge from the default
#if R_GE_version >= 9
        dd->haveRaster = 2;        /* yes */
        dd->haveTransparency = 2;  /* yes */
        dd->haveTransparentBg = 3; /* yes, full alpha range */
        dd->haveCapture = 2;       /* yes */
        dd->haveLocator = 1;       /* yes */
#endif

#if R_GE_version >= 13
        dd->deviceVersion = (R_GE_version > CAIROGD_MAX_GE_VERSION) ? CAIROGD_MAX_GE_VERSION : R_GE_version;
#endif
        // Connect CairoGD
        dd->deviceSpecific = gd_owner.release();
        dd->canClip = TRUE;
        dd->canHAdj = 2; // full horizontal adjustment
        dd->canChangeGamma = FALSE;
        dd->displayListOn = FALSE; // in-memory, not interactive
        dd->useRotatedTextInContour = FALSE;
    }
    END_SUSPEND_INTERRUPTS;

    // Register the device with R
    GEDevDesc* gdd = GEcreateDevDesc(dd);
    dd_owner.release(); // R now owns dd
                        //
    GEaddDevice2(gdd, devname.c_str());
    GEinitDisplayList(gdd);

    return GEdeviceNumber(gdd);
}
