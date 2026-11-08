/*
 *  termgd: an R graphics device displaying plots in the terminal
 *
 *  The drawing code is derived from the Cairo device of R (cairoBM.c, cairoFns.c):
 *  Copyright (C) 1997--2025  R Core Team, GPL (>= 2).
 */

#include "termgd.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string_view>

#include <cairo-ft.h>
#include <fontconfig/fontconfig.h>

#include <cpp11.hpp>
#include <R_ext/Callbacks.h>

#include "icecream.hpp"

namespace
{

termgd* self(pDevDesc dd)
{
    return static_cast<termgd*>(dd->deviceSpecific);
}

/// Run f() as the boundary between C++ and R's C code. cpp11::stop() and cpp11::warning() report R
/// conditions as C++ exceptions, which must not propagate into R: translate them back, as the
/// BEGIN_CPP11/END_CPP11 macros do for functions called with .Call().
template <typename F> auto guarded(F&& f) -> decltype(f())
{
    SEXP token = R_NilValue;
    char message[1024] = "";
    try
    {
        return f();
    }
    catch(cpp11::unwind_exception& e)
    {
        token = e.token;
    }
    catch(std::exception& e)
    {
        std::strncpy(message, e.what(), sizeof(message) - 1);
    }
    catch(...)
    {
        std::strncpy(message, "C++ error (unknown cause)", sizeof(message) - 1);
    }
    if(message[0] != '\0')
        Rf_errorcall(R_NilValue, "%s", message);
    R_ContinueUnwind(token);
}

/// Adapts a termgd member function to the C callback R expects:
/// the pDevDesc argument R appends is turned into the object pointer.
template <auto Method> struct Bind;
template <typename R, typename... Args, R (termgd::*Method)(Args...)>
struct Bind<Method>
{
    static R call(Args... args, pDevDesc dd)
    {
        return guarded([&]() -> R { return (self(dd)->*Method)(args...); });
    }
};

void closeDevice(pDevDesc dd)
{
    delete self(dd);
}

/// Called by R after every top-level task: display the finished plot
Rboolean onTaskDone(SEXP, SEXP, Rboolean, Rboolean, void* data)
{
    return guarded(
        [&]() -> Rboolean
        {
            static_cast<termgd*>(data)->flush();
            return TRUE;
        });
}

/// Index of the first free slot of a resource table (the table grows if full)
template <typename T> int newIndex(std::vector<T*>& table)
{
    for(size_t i = 0; i < table.size(); i++)
        if(table[i] == nullptr)
            return static_cast<int>(i);
    table.push_back(nullptr);
    return static_cast<int>(table.size() - 1);
}

void CairoCol(unsigned int col, double* R, double* G, double* B)
{
    *R = R_RED(col) / 255.0;
    *G = R_GREEN(col) / 255.0;
    *B = R_BLUE(col) / 255.0;
}

cairo_extend_t CairoExtend(int extend)
{
    switch(extend)
    {
        case R_GE_patternExtendPad: return CAIRO_EXTEND_PAD;
        case R_GE_patternExtendReflect: return CAIRO_EXTEND_REFLECT;
        case R_GE_patternExtendRepeat: return CAIRO_EXTEND_REPEAT;
        default: return CAIRO_EXTEND_NONE;
    }
}

cairo_pattern_t* CairoLinearGradient(SEXP gradient)
{
    unsigned int col;
    unsigned int alpha;
    double red, blue, green;
    int i, nStops = R_GE_linearGradientNumStops(gradient);
    double stop;
    cairo_pattern_t* cairo_gradient = cairo_pattern_create_linear(
        R_GE_linearGradientX1(gradient), R_GE_linearGradientY1(gradient),
        R_GE_linearGradientX2(gradient), R_GE_linearGradientY2(gradient));
    for(i = 0; i < nStops; i++)
    {
        col = R_GE_linearGradientColour(gradient, i);
        stop = R_GE_linearGradientStop(gradient, i);
        CairoCol(col, &red, &green, &blue);
        alpha = R_ALPHA(col);
        if(alpha == 255)
            cairo_pattern_add_color_stop_rgb(cairo_gradient, stop, red, green, blue);
        else
            cairo_pattern_add_color_stop_rgba(cairo_gradient, stop, red, green, blue, alpha / 255.0);
    }
    cairo_pattern_set_extend(cairo_gradient, CairoExtend(R_GE_linearGradientExtend(gradient)));
    return cairo_gradient;
}

cairo_pattern_t* CairoRadialGradient(SEXP gradient)
{
    unsigned int col;
    unsigned int alpha;
    double red, blue, green;
    int i, nStops = R_GE_radialGradientNumStops(gradient);
    double stop;
    cairo_pattern_t* cairo_gradient = cairo_pattern_create_radial(
        R_GE_radialGradientCX1(gradient), R_GE_radialGradientCY1(gradient), R_GE_radialGradientR1(gradient),
        R_GE_radialGradientCX2(gradient), R_GE_radialGradientCY2(gradient), R_GE_radialGradientR2(gradient));
    for(i = 0; i < nStops; i++)
    {
        col = R_GE_radialGradientColour(gradient, i);
        stop = R_GE_radialGradientStop(gradient, i);
        CairoCol(col, &red, &green, &blue);
        alpha = R_ALPHA(col);
        if(alpha == 255)
            cairo_pattern_add_color_stop_rgb(cairo_gradient, stop, red, green, blue);
        else
            cairo_pattern_add_color_stop_rgba(cairo_gradient, stop, red, green, blue, alpha / 255.0);
    }
    cairo_pattern_set_extend(cairo_gradient, CairoExtend(R_GE_radialGradientExtend(gradient)));
    return cairo_gradient;
}

cairo_operator_t CairoOperator(int op)
{
    cairo_operator_t cairo_op = CAIRO_OPERATOR_OVER;
    switch(op)
    {
        case R_GE_compositeClear: cairo_op = CAIRO_OPERATOR_CLEAR; break;
        case R_GE_compositeSource: cairo_op = CAIRO_OPERATOR_SOURCE; break;
        case R_GE_compositeOver: cairo_op = CAIRO_OPERATOR_OVER; break;
        case R_GE_compositeIn: cairo_op = CAIRO_OPERATOR_IN; break;
        case R_GE_compositeOut: cairo_op = CAIRO_OPERATOR_OUT; break;
        case R_GE_compositeAtop: cairo_op = CAIRO_OPERATOR_ATOP; break;
        case R_GE_compositeDest: cairo_op = CAIRO_OPERATOR_DEST; break;
        case R_GE_compositeDestOver: cairo_op = CAIRO_OPERATOR_DEST_OVER; break;
        case R_GE_compositeDestIn: cairo_op = CAIRO_OPERATOR_DEST_IN; break;
        case R_GE_compositeDestOut: cairo_op = CAIRO_OPERATOR_DEST_OUT; break;
        case R_GE_compositeDestAtop: cairo_op = CAIRO_OPERATOR_DEST_ATOP; break;
        case R_GE_compositeXor: cairo_op = CAIRO_OPERATOR_XOR; break;
        case R_GE_compositeAdd: cairo_op = CAIRO_OPERATOR_ADD; break;
        case R_GE_compositeSaturate: cairo_op = CAIRO_OPERATOR_SATURATE; break;
        case R_GE_compositeMultiply: cairo_op = CAIRO_OPERATOR_MULTIPLY; break;
        case R_GE_compositeScreen: cairo_op = CAIRO_OPERATOR_SCREEN; break;
        case R_GE_compositeOverlay: cairo_op = CAIRO_OPERATOR_OVERLAY; break;
        case R_GE_compositeDarken: cairo_op = CAIRO_OPERATOR_DARKEN; break;
        case R_GE_compositeLighten: cairo_op = CAIRO_OPERATOR_LIGHTEN; break;
        case R_GE_compositeColorDodge: cairo_op = CAIRO_OPERATOR_COLOR_DODGE; break;
        case R_GE_compositeColorBurn: cairo_op = CAIRO_OPERATOR_COLOR_BURN; break;
        case R_GE_compositeHardLight: cairo_op = CAIRO_OPERATOR_HARD_LIGHT; break;
        case R_GE_compositeSoftLight: cairo_op = CAIRO_OPERATOR_SOFT_LIGHT; break;
        case R_GE_compositeDifference: cairo_op = CAIRO_OPERATOR_DIFFERENCE; break;
        case R_GE_compositeExclusion: cairo_op = CAIRO_OPERATOR_EXCLUSION; break;
    }
    return cairo_op;
}

/// The returned surface reads from imageData, which must outlive it
cairo_surface_t* createImageSurface(unsigned int* raster, int w, int h, std::vector<unsigned char>& imageData)
{
    int i;
    imageData.resize(4 * static_cast<size_t>(w) * h);
    /* The R ABGR needs to be converted to a Cairo ARGB
     * AND values need to by premultiplied by alpha
     */
    for(i = 0; i < w * h; i++)
    {
        int alpha = R_ALPHA(raster[i]);
        imageData[i * 4 + 3] = (unsigned char) alpha;
        if(alpha < 255)
        {
            imageData[i * 4 + 2] = (unsigned char) (R_RED(raster[i]) * alpha / 255);
            imageData[i * 4 + 1] = (unsigned char) (R_GREEN(raster[i]) * alpha / 255);
            imageData[i * 4 + 0] = (unsigned char) (R_BLUE(raster[i]) * alpha / 255);
        }
        else
        {
            imageData[i * 4 + 2] = R_RED(raster[i]);
            imageData[i * 4 + 1] = R_GREEN(raster[i]);
            imageData[i * 4 + 0] = R_BLUE(raster[i]);
        }
    }
    return cairo_image_surface_create_for_data(imageData.data(), CAIRO_FORMAT_ARGB32, w, h, 4 * w);
}

PangoFontDescription* PG_getFont(const pGEcontext gc, double fs, const char* family, const char* symbolfamily)
{
    PangoFontDescription* fontdesc;
    gint face = gc->fontface;
    double size = gc->cex * gc->ps * fs, ssize = PANGO_SCALE * size;
    const char *times = "times", *hv = "Helvetica";

    if(face < 1 || face > 5)
        face = 1;

    fontdesc = pango_font_description_new();
    if(face == 5)
    {
        pango_font_description_set_family(fontdesc, symbolfamily);
    }
    else
    {
        const char* fm = gc->fontfamily;
        if(!fm[0])
            fm = family;
        if(std::string_view(fm) == "mono")
            fm = "courier";
        else if(std::string_view(fm) == "serif")
            fm = times;
        else if(std::string_view(fm) == "sans")
            fm = hv;
        pango_font_description_set_family(fontdesc, fm);
        if(face == 2 || face == 4)
            pango_font_description_set_weight(fontdesc, PANGO_WEIGHT_BOLD);
        if(face == 3 || face == 4)
            pango_font_description_set_style(fontdesc, PANGO_STYLE_OBLIQUE);
    }
    /* seems a ssize < 1 gums up pango, PR#14369 */
    if(ssize < 1)
        ssize = 1.0;
    pango_font_description_set_size(fontdesc, (gint) ssize);

    return fontdesc;
}

PangoLayout* PG_layout(PangoFontDescription* desc, cairo_t* cc, const char* str)
{
    PangoLayout* layout = pango_cairo_create_layout(cc);
    pango_layout_set_font_description(layout, desc);
    pango_layout_set_text(layout, str, -1);
    return layout;
}

void PG_text_extents(cairo_t*, PangoLayout* layout, gint* lbearing, gint* rbearing, gint* width, gint* ascent,
                     gint* descent, int ink)
{
    PangoRectangle rect, lrect;

    pango_layout_line_get_pixel_extents(pango_layout_get_line(layout, 0), &rect, &lrect);

    if(width)
        *width = lrect.width;
    if(ink)
    {
        if(ascent)
            *ascent = PANGO_ASCENT(rect);
        if(descent)
            *descent = PANGO_DESCENT(rect);
        if(lbearing)
            *lbearing = PANGO_LBEARING(rect);
        if(rbearing)
            *rbearing = PANGO_RBEARING(rect);
    }
    else
    {
        if(ascent)
            *ascent = PANGO_ASCENT(lrect);
        if(descent)
            *descent = PANGO_DESCENT(lrect);
        if(lbearing)
            *lbearing = PANGO_LBEARING(lrect);
        if(rbearing)
            *rbearing = PANGO_RBEARING(lrect);
    }
}

void applyFontVar(cairo_t* cc, cairo_font_face_t* cairo_face, SEXP font, int numVar)
{
    int i;
    int success = 0;
    cairo_scaled_font_t* scaled_font;
    cairo_matrix_t font_matrix;
    cairo_matrix_t ctm;
    cairo_font_options_t* options;
    cairo_get_font_matrix(cc, &font_matrix);
    cairo_get_matrix(cc, &ctm);
    options = cairo_font_options_create();
    if(cairo_font_options_status(options) == CAIRO_STATUS_SUCCESS)
    {
        char variations[1024];
        int written, offset = 0;
        const char* format1 = "%s";
        const char* format2 = ",%s";
        const char* format;
        for(i = 0; i < numVar; i++)
        {
            if(i == 0)
                format = format1;
            else
                format = format2;
            /* Axis names guaranteed to be ASCII letters in R code */
            written = snprintf(variations + offset, 1024 - offset, format, R_GE_glyphFontVarFormatted(font, i));
            if(written < 0 || written > 1024 - offset)
            {
                cpp11::warning("Font variations too long");
                i = numVar;
            }
            else
            {
                offset = offset + written;
            }
        }
        cairo_font_options_set_variations(options, variations);
        scaled_font = cairo_scaled_font_create(cairo_face, &font_matrix, &ctm, options);
        if(scaled_font && cairo_scaled_font_status(scaled_font) == CAIRO_STATUS_SUCCESS)
        {
            cairo_set_scaled_font(cc, scaled_font);
            cairo_scaled_font_destroy(scaled_font);
            success = 1;
        }
    }
    cairo_font_options_destroy(options);
    if(!success)
    {
        cpp11::warning("Failed to apply font variations");
    }
}

SEXP Cairo_Capabilities(SEXP capabilities)
{
    return guarded(
        [&]() -> SEXP
        {
            cpp11::writable::list caps(capabilities);

            caps[R_GE_capability_patterns] = cpp11::writable::integers{
                R_GE_linearGradientPattern, R_GE_radialGradientPattern, R_GE_tilingPattern};
            caps[R_GE_capability_clippingPaths] = cpp11::writable::integers{1};
            caps[R_GE_capability_masks] = cpp11::writable::integers{R_GE_alphaMask};
            caps[R_GE_capability_compositing] = cpp11::writable::integers{
                R_GE_compositeMultiply,  R_GE_compositeScreen,    R_GE_compositeOverlay,
                R_GE_compositeDarken,    R_GE_compositeLighten,   R_GE_compositeColorDodge,
                R_GE_compositeColorBurn, R_GE_compositeHardLight, R_GE_compositeSoftLight,
                R_GE_compositeDifference, R_GE_compositeExclusion, R_GE_compositeClear,
                R_GE_compositeSource,    R_GE_compositeOver,      R_GE_compositeIn,
                R_GE_compositeOut,       R_GE_compositeAtop,      R_GE_compositeDest,
                R_GE_compositeDestOver,  R_GE_compositeDestIn,    R_GE_compositeDestOut,
                R_GE_compositeDestAtop,  R_GE_compositeXor,       R_GE_compositeAdd,
                R_GE_compositeSaturate};
            caps[R_GE_capability_transformations] = cpp11::writable::integers{1};
            caps[R_GE_capability_paths] = cpp11::writable::integers{1};
            caps[R_GE_capability_glyphs] = cpp11::writable::integers{1};
            caps[R_GE_capability_variableFonts] = cpp11::writable::integers{1};

            return caps;
        });
}

} // namespace

// ---------------------------------------------------------------------------
// Construction and device setup (from BMDeviceDriver / BM_Open / BM_Close)
// ---------------------------------------------------------------------------

termgd::termgd(int width, int height, double pointsize, int bg, int res, int aa, std::string family,
               std::string symbolfamily, GfxProtocol protocol)
    : windowWidth(width),
      windowHeight(height),
      bg(bg),
      startps(pointsize),
      basefontfamily(std::move(family)),
      symbolfamily(std::move(symbolfamily)),
      protocol(protocol)
{
    int res0 = (res > 0) ? res : 72;
    /* Pango's default resolution is 96 dpi */
    fontscale = res0 / 96.0;
    lwdscale = res0 / 96.0;
    ipr = 1.0 / res0;
    switch(aa)
    {
        case 2: antialias = CAIRO_ANTIALIAS_NONE; break;
        case 3: antialias = CAIRO_ANTIALIAS_GRAY; break;
        case 4: antialias = CAIRO_ANTIALIAS_SUBPIXEL; break;
        default: antialias = CAIRO_ANTIALIAS_DEFAULT;
    }
    switch(protocol)
    {
        case GfxProtocol::kitty: gfx = std::make_unique<KittyGraphics>(); break;
        case GfxProtocol::iterm2: gfx = std::make_unique<ITermGraphics>(); break;
        case GfxProtocol::sixel: gfx = std::make_unique<SixelGraphics>(); break;
    }

    IC(gfx);
}

termgd::~termgd()
{
    if(!callback_name.empty())
        Rf_removeTaskCallbackByName(callback_name.c_str());
    for(auto g : groups)
        if(g != nullptr && g != nullGroup)
            cairo_pattern_destroy(g);
    for(auto m : masks)
        if(m != nullptr)
            cairo_pattern_destroy(m);
    for(auto c : clippaths)
        if(c != nullptr)
            cairo_path_destroy(c);
    for(auto p : patterns)
        if(p != nullptr)
            cairo_pattern_destroy(p);
    if(nullGroup)
        cairo_pattern_destroy(nullGroup);
    if(cc)
        cairo_destroy(cc);
    if(cs)
        cairo_surface_destroy(cs);
}

bool termgd::open(pDevDesc dd)
{
    IC();
    cairo_status_t res;

    cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, windowWidth, windowHeight);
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

    nullGroup = cairo_pattern_create_rgb(0, 0, 0);

    /* Set up Data Structures  */
    dd->size = Bind<&termgd::Cairo_Size>::call;
    dd->mode = Bind<&termgd::Cairo_Mode>::call;
    dd->newPage = Bind<&termgd::Cairo_NewPage>::call;
    dd->close = closeDevice;
    dd->clip = Bind<&termgd::Cairo_Clip>::call;
    dd->rect = Bind<&termgd::Cairo_Rect>::call;
    dd->circle = Bind<&termgd::Cairo_Circle>::call;
    dd->line = Bind<&termgd::Cairo_Line>::call;
    dd->polyline = Bind<&termgd::Cairo_Polyline>::call;
    dd->polygon = Bind<&termgd::Cairo_Polygon>::call;
    dd->path = Bind<&termgd::Cairo_Path>::call;
    dd->raster = Bind<&termgd::Cairo_Raster>::call;
    dd->metricInfo = Bind<&termgd::PangoCairo_MetricInfo>::call;
    dd->strWidth = dd->strWidthUTF8 = Bind<&termgd::PangoCairo_StrWidth>::call;
    dd->text = dd->textUTF8 = Bind<&termgd::PangoCairo_Text>::call;
    dd->hasTextUTF8 = TRUE;
    dd->wantSymbolUTF8 = TRUE;
    dd->useRotatedTextInContour = FALSE;

    dd->haveTransparency = 2;
    dd->haveRaster = 2;
    dd->haveTransparentBg = 2;

    dd->setPattern = Bind<&termgd::Cairo_SetPattern>::call;
    dd->releasePattern = Bind<&termgd::Cairo_ReleasePattern>::call;
    dd->setClipPath = Bind<&termgd::Cairo_SetClipPath>::call;
    dd->releaseClipPath = Bind<&termgd::Cairo_ReleaseClipPath>::call;
    dd->setMask = Bind<&termgd::Cairo_SetMask>::call;
    dd->releaseMask = Bind<&termgd::Cairo_ReleaseMask>::call;
    dd->defineGroup = Bind<&termgd::Cairo_DefineGroup>::call;
    dd->useGroup = Bind<&termgd::Cairo_UseGroup>::call;
    dd->releaseGroup = Bind<&termgd::Cairo_ReleaseGroup>::call;
    dd->stroke = Bind<&termgd::Cairo_Stroke>::call;
    dd->fill = Bind<&termgd::Cairo_Fill>::call;
    dd->fillStroke = Bind<&termgd::Cairo_FillStroke>::call;
    dd->capabilities = Cairo_Capabilities;
    dd->glyph = Bind<&termgd::Cairo_Glyph>::call;

    dd->left = 0;
    dd->right = windowWidth;
    dd->top = 0;
    dd->bottom = windowHeight;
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
    dd->displayListOn = FALSE;
    dd->deviceVersion = R_GE_fontVar;

    dd->deviceSpecific = this;

    /* iterm2 and sixel: display once the top-level task (the plot) is complete */
    if(protocol != GfxProtocol::kitty)
    {
        callback_name = "termgd-" + std::to_string(reinterpret_cast<uintptr_t>(this));
        Rf_addTaskCallback(onTaskDone, this, nullptr, callback_name.c_str(), nullptr);
    }

    IC(cs, cc, dd);

    return true;
}

// ---------------------------------------------------------------------------
// Terminal display
// ---------------------------------------------------------------------------

void termgd::present(bool again)
{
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

    image_id = gfx->send_image(png, image_id);
    if(again)
        gfx->display_again(image_id);
    else
        gfx->display_at_cursor(image_id, 0);
    placed = true;
    dirty = false;
}

void termgd::show_plot()
{
    present(false);
}

void termgd::flush()
{
    if(dirty)
        show_plot();
}

/* Called by the graphics engine around every drawing operation. The surface is
   marked as changed when drawing starts; the display policy is applied when it
   ends. kitty: update the display at every change. iterm2/sixel: wait for the
   task callback, otherwise every intermediate step would end up in the terminal. */
void termgd::Cairo_Mode(int mode)
{
    if(mode == 1)
        dirty = true;
    else if(mode == 0 && dirty && protocol == GfxProtocol::kitty)
        present(placed);
}

// ---------------------------------------------------------------------------
// From cairoBM.c
// ---------------------------------------------------------------------------

void termgd::Cairo_Size(double* left, double* right, double* bottom, double* top)
{
    *left = 0.0;
    *right = windowWidth;
    *bottom = windowHeight;
    *top = 0.0;
}

void termgd::Cairo_NewPage(const pGEcontext gc)
{
    cairo_reset_clip(cc);
    CairoColor(R_OPAQUE(gc->fill) ? gc->fill : bg);
    cairo_new_path(cc);
    cairo_paint(cc);
    dirty = true;
    placed = false;
}

// ---------------------------------------------------------------------------
// From cairoFns.c
// ---------------------------------------------------------------------------

/* Evaluate an R function taking no argument, drawing on this device.
   (R's own devices use Rf_eval_with_gd, which is not part of the public API.) */
void termgd::play(SEXP fn)
{
    cpp11::function f(fn);
    f();
}

void termgd::CairoColor(unsigned int col)
{
    unsigned int alpha = R_ALPHA(col);
    double red, blue, green;

    CairoCol(col, &red, &green, &blue);

    /* This optimization should not be necessary, but alpha = 1 seems
       to cause image fallback in some backends */
    if(alpha == 255)
        cairo_set_source_rgb(cc, red, green, blue);
    else
        cairo_set_source_rgba(cc, red, green, blue, alpha / 255.0);
}

/*
 ***************************
 * Patterns
 ***************************
 */

cairo_pattern_t* termgd::CairoTilingPattern(SEXP pattern)
{
    cairo_pattern_t* cairo_tiling;
    /* Start new group - drawing is redirected to this group */
    cairo_push_group(cc);
    /* Scale the drawing to fill the temporary group surface */
    cairo_matrix_t tm;
    cairo_matrix_init_identity(&tm);
    cairo_matrix_scale(&tm, windowWidth / R_GE_tilingPatternWidth(pattern),
                       windowHeight / R_GE_tilingPatternHeight(pattern));
    cairo_matrix_translate(&tm, -R_GE_tilingPatternX(pattern), -R_GE_tilingPatternY(pattern));
    cairo_set_matrix(cc, &tm);
    /* Play the pattern function to build the pattern */
    play(R_GE_tilingPatternFunction(pattern));
    /* Close group and return resulting pattern */
    cairo_tiling = cairo_pop_group(cc);
    /* Scale the pattern to its proper size */
    cairo_matrix_init_identity(&tm);
    cairo_matrix_scale(&tm, windowWidth / R_GE_tilingPatternWidth(pattern),
                       windowHeight / R_GE_tilingPatternHeight(pattern));
    cairo_matrix_translate(&tm, -R_GE_tilingPatternX(pattern), -R_GE_tilingPatternY(pattern));
    cairo_pattern_set_matrix(cairo_tiling, &tm);
    cairo_pattern_set_extend(cairo_tiling, CairoExtend(R_GE_tilingPatternExtend(pattern)));
    return cairo_tiling;
}

cairo_pattern_t* termgd::CairoCreatePattern(SEXP pattern)
{
    cairo_pattern_t* cairo_pattern = nullptr;
    switch(R_GE_patternType(pattern))
    {
        case R_GE_linearGradientPattern: cairo_pattern = CairoLinearGradient(pattern); break;
        case R_GE_radialGradientPattern: cairo_pattern = CairoRadialGradient(pattern); break;
        case R_GE_tilingPattern: cairo_pattern = CairoTilingPattern(pattern); break;
    }
    return cairo_pattern;
}

SEXP termgd::Cairo_SetPattern(SEXP pattern)
{
    int index = newIndex(patterns);
    if(index >= 0)
    {
        cairo_pattern_t* cairo_pattern = CairoCreatePattern(pattern);
        patterns[index] = cairo_pattern;
    }
    cpp11::writable::integers ref{index};
    return ref;
}

void termgd::Cairo_ReleasePattern(SEXP ref)
{
    /* NULL means release all patterns */
    if(ref == R_NilValue)
    {
        for(auto& p : patterns)
            if(p != nullptr)
            {
                cairo_pattern_destroy(p);
                p = nullptr;
            }
    }
    else
    {
        int index = cpp11::integers(ref)[0];
        if(patterns[index])
        {
            cairo_pattern_destroy(patterns[index]);
            patterns[index] = nullptr;
        }
        else
        {
            cpp11::warning("Attempt to release non-existent pattern");
        }
    }
}

void termgd::CairoPatternFill(SEXP ref)
{
    int index = cpp11::integers(ref)[0];
    if(index >= 0)
    {
        cairo_set_source(cc, patterns[index]);
    }
    else
    {
        /* Patterns may have been exhausted */
        cairo_set_source_rgba(cc, 0.0, 0.0, 0.0, 0.0);
    }
    cairo_fill_preserve(cc);
}

/*
 ***************************
 * Clipping paths
 ***************************
 */

cairo_path_t* termgd::CairoCreateClipPath(SEXP clipPath)
{
    cairo_path_t* cairo_clippath;
    /* Save the current path */
    cairo_path_t* cairo_saved_path = cairo_copy_path(cc);
    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the clipPath function to build the clipping path */
    play(clipPath);
    /* Apply path fill rule */
    switch(R_GE_clipPathFillRule(clipPath))
    {
        case R_GE_nonZeroWindingRule: cairo_set_fill_rule(cc, CAIRO_FILL_RULE_WINDING); break;
        case R_GE_evenOddRule: cairo_set_fill_rule(cc, CAIRO_FILL_RULE_EVEN_ODD); break;
    }
    /* Set the clipping region from the path */
    cairo_reset_clip(cc);
    cairo_clip_preserve(cc);
    /* Save the clipping path (for reuse) */
    cairo_clippath = cairo_copy_path(cc);
    /* Clear the path again */
    cairo_new_path(cc);
    /* Decrement the "appending" count */
    appending--;
    /* Restore the saved path */
    cairo_append_path(cc, cairo_saved_path);
    /* Destroy the saved path */
    cairo_path_destroy(cairo_saved_path);
    /* Return the clipping path */
    return cairo_clippath;
}

void termgd::CairoReuseClipPath(cairo_path_t* cairo_clippath)
{
    /* Save the current path */
    cairo_path_t* cairo_saved_path = cairo_copy_path(cc);
    /* Clear the current path */
    cairo_new_path(cc);
    /* Append the clipping path */
    cairo_append_path(cc, cairo_clippath);
    /* Set the clipping region from the path (which clears the path) */
    cairo_reset_clip(cc);
    cairo_clip(cc);
    /* Restore the saved path */
    cairo_append_path(cc, cairo_saved_path);
    /* Destroy the saved path */
    cairo_path_destroy(cairo_saved_path);
}

SEXP termgd::Cairo_SetClipPath(SEXP path, SEXP ref)
{
    cairo_path_t* cairo_clippath;
    cpp11::sexp newref = R_NilValue;

    if(ref == R_NilValue)
    {
        /* Must generate new ref */
        int index = newIndex(clippaths);
        /* Create this clipping path */
        cairo_clippath = CairoCreateClipPath(path);
        clippaths[index] = cairo_clippath;
        newref = cpp11::writable::integers{index};
    }
    else
    {
        /* Reuse indexed clip path */
        int index = cpp11::integers(ref)[0];
        if(clippaths[index])
        {
            CairoReuseClipPath(clippaths[index]);
        }
        else
        {
            /* BUT if index clip path does not exist, create a new one */
            cairo_clippath = CairoCreateClipPath(path);
            clippaths[index] = cairo_clippath;
            cpp11::warning("Attempt to reuse non-existent clipping path");
        }
    }

    return newref;
}

void termgd::Cairo_ReleaseClipPath(SEXP ref)
{
    /* NULL means release all clipping paths */
    if(ref == R_NilValue)
    {
        for(auto& c : clippaths)
            if(c != nullptr)
            {
                cairo_path_destroy(c);
                c = nullptr;
            }
    }
    else
    {
        cpp11::integers indices(ref);
        for(R_xlen_t i = 0; i < indices.size(); i++)
        {
            int index = indices[i];
            if(clippaths[index])
            {
                cairo_path_destroy(clippaths[index]);
                clippaths[index] = nullptr;
            }
            else
            {
                cpp11::warning("Attempt to release non-existent clipping path");
            }
        }
    }
}

/*
 ***************************
 * Masks
 ***************************
 */

cairo_pattern_t* termgd::CairoCreateMask(SEXP mask)
{
    /* Start new group - drawing is redirected to this group */
    cairo_push_group(cc);
    /* Start with "over" operator */
    cairo_set_operator(cc, CAIRO_OPERATOR_OVER);
    /* Play the mask function to build the mask */
    play(mask);
    /* Close group and return resulting mask */
    return cairo_pop_group(cc);
}

SEXP termgd::Cairo_SetMask(SEXP mask, SEXP ref)
{
    int index;
    cairo_pattern_t* cairo_mask;
    cpp11::sexp newref = R_NilValue;

    if(mask == R_NilValue)
    {
        /* Set NO mask */
        index = -1;
    }
    else if(R_GE_maskType(mask) == R_GE_luminanceMask)
    {
        cpp11::warning("Ignored luminance mask (not supported on this device)");
        /* Set NO mask */
        index = -1;
    }
    else
    {
        if(ref == R_NilValue)
        {
            /* Create a new mask */
            index = newIndex(masks);
            cairo_mask = CairoCreateMask(mask);
            masks[index] = cairo_mask;
        }
        else
        {
            /* Reuse existing mask */
            index = cpp11::integers(ref)[0];
            if(index >= 0 && !masks[index])
            {
                /* But if it does not exist, make a new one */
                index = newIndex(masks);
                cairo_mask = CairoCreateMask(mask);
                masks[index] = cairo_mask;
            }
        }
        newref = cpp11::writable::integers{index};
    }

    currentMask = index;

    return newref;
}

void termgd::Cairo_ReleaseMask(SEXP ref)
{
    /* NULL means release all masks */
    if(ref == R_NilValue)
    {
        for(auto& m : masks)
            if(m != nullptr)
            {
                cairo_pattern_destroy(m);
                m = nullptr;
            }
        currentMask = -1;
    }
    else
    {
        cpp11::integers indices(ref);
        for(R_xlen_t i = 0; i < indices.size(); i++)
        {
            int index = indices[i];
            if(masks[index])
            {
                cairo_pattern_destroy(masks[index]);
                masks[index] = nullptr;
            }
            else
            {
                cpp11::warning("Attempt to release non-existent mask");
            }
        }
    }
}

/*
 ***************************
 * Groups
 ***************************
 */

cairo_pattern_t* termgd::CairoCreateGroup(SEXP src, int op, SEXP dst)
{
    cairo_pattern_t* cairo_group;

    /* Start new group - drawing is redirected to this group */
    cairo_push_group(cc);
    /* Start with "over" operator */
    cairo_set_operator(cc, CAIRO_OPERATOR_OVER);

    if(dst != R_NilValue)
    {
        /* Play the destination function to draw the destination */
        play(dst);
    }
    /* Set the group operator */
    cairo_set_operator(cc, CairoOperator(op));
    /* Play the source function to draw the source */
    play(src);

    /* Close group and return the resulting pattern */
    cairo_group = cairo_pop_group(cc);

    return cairo_group;
}

SEXP termgd::Cairo_DefineGroup(SEXP src, int op, SEXP dst)
{
    cairo_pattern_t* cairo_group;

    /* Create a new group */
    int index = newIndex(groups);
    /* Place temporary hold on this slot in case of group within group */
    groups[index] = nullGroup;
    int savedGroup = currentGroup;
    currentGroup = index;
    cairo_group = CairoCreateGroup(src, op, dst);
    currentGroup = savedGroup;
    groups[index] = cairo_group;

    cpp11::writable::integers ref{index};
    return ref;
}

void termgd::Cairo_UseGroup(SEXP ref, SEXP trans)
{
    int index;
    cairo_matrix_t transform;
    bool grouping = false;

    index = cpp11::integers(ref)[0];
    if(index < 0)
    {
        cpp11::warning("Groups exhausted");
        return;
    }

    if(index >= 0 && !groups[index])
    {
        cpp11::warning("Unknown group ");
        return;
    }

    if(!appending)
    {
        grouping = cairoBegin();
    }

    /* Draw the group */
    cairo_save(cc);

    if(trans != R_NilValue)
    {
        cpp11::doubles t(trans);
        transform.xx = t[0];
        transform.yx = t[3];
        transform.xy = t[1];
        transform.yy = t[4];
        transform.x0 = t[2];
        transform.y0 = t[5];

        cairo_transform(cc, &transform);
    }

    cairo_set_source(cc, groups[index]);
    cairo_paint(cc);

    cairo_restore(cc);

    if(!appending)
    {
        cairoEnd(grouping);
    }
}

void termgd::Cairo_ReleaseGroup(SEXP ref)
{
    /* NULL means release all groups */
    if(ref == R_NilValue)
    {
        for(auto& g : groups)
            if(g != nullptr && g != nullGroup)
            {
                cairo_pattern_destroy(g);
                g = nullptr;
            }
        currentGroup = -1;
    }
    else
    {
        cpp11::integers indices(ref);
        for(R_xlen_t i = 0; i < indices.size(); i++)
        {
            int index = indices[i];
            if(groups[index])
            {
                cairo_pattern_destroy(groups[index]);
                groups[index] = nullptr;
            }
            else
            {
                cpp11::warning("Attempt to release non-existent group");
            }
        }
    }
}

/*
 ***************************
 * Rendering
 ***************************
 */

void termgd::CairoLineType(const pGEcontext gc)
{
    double lwd = gc->lwd;
    cairo_line_cap_t lcap = CAIRO_LINE_CAP_SQUARE;
    cairo_line_join_t ljoin = CAIRO_LINE_JOIN_ROUND;
    switch(gc->lend)
    {
        case GE_ROUND_CAP: lcap = CAIRO_LINE_CAP_ROUND; break;
        case GE_BUTT_CAP: lcap = CAIRO_LINE_CAP_BUTT; break;
        case GE_SQUARE_CAP: lcap = CAIRO_LINE_CAP_SQUARE; break;
    }
    switch(gc->ljoin)
    {
        case GE_ROUND_JOIN: ljoin = CAIRO_LINE_JOIN_ROUND; break;
        case GE_MITRE_JOIN: ljoin = CAIRO_LINE_JOIN_MITER; break;
        case GE_BEVEL_JOIN: ljoin = CAIRO_LINE_JOIN_BEVEL; break;
    }
    cairo_set_line_width(cc, (lwd > 0.01 ? lwd : 0.01) * lwdscale);
    cairo_set_line_cap(cc, lcap);
    cairo_set_line_join(cc, ljoin);
    cairo_set_miter_limit(cc, gc->lmitre);

    if(gc->lty == 0 || gc->lty == -1 || cpp11::is_na(gc->lty))
        cairo_set_dash(cc, nullptr, 0, 0);
    else
    {
        double ls[16], lwd = (gc->lwd > 1) ? gc->lwd : 1;
        int l;
        /* Use unsigned int otherwise right shift of 'dt'
           may not terminate for loop */
        unsigned int dt = gc->lty;
        for(l = 0; dt != 0; dt >>= 4, l++)
            ls[l] = (dt & 0xF) * lwd * lwdscale;
        cairo_set_dash(cc, ls, l, 0);
    }
}

void termgd::Cairo_Clip(double x0, double x1, double y0, double y1)
{
    if(x1 < x0)
    {
        double h = x1;
        x1 = x0;
        x0 = h;
    };
    if(y1 < y0)
    {
        double h = y1;
        y1 = y0;
        y0 = h;
    };

    cairo_reset_clip(cc);
    cairo_new_path(cc);
    cairo_rectangle(cc, x0, y0, x1 - x0, y1 - y0);
    cairo_clip(cc);
}

bool termgd::implicitGroup()
{
    return currentGroup >= 0 && (cairo_get_operator(cc) == CAIRO_OPERATOR_CLEAR ||
                                 cairo_get_operator(cc) == CAIRO_OPERATOR_SOURCE);
}

/* Set up for drawing a shape */
bool termgd::cairoBegin()
{
    bool grouping = implicitGroup();
    if(currentMask >= 0)
    {
        /* If masking, draw temporary pattern */
        cairo_push_group(cc);
    }
    if(grouping)
    {
        cairo_push_group(cc);
    }
    return grouping;
}

void termgd::cairoEnd(bool grouping)
{
    if(grouping)
    {
        cairo_pattern_t* source = cairo_pop_group(cc);
        cairo_set_source(cc, source);
        cairo_paint(cc);
        cairo_pattern_destroy(source);
    }
    if(currentMask >= 0)
    {
        /* If masking, use temporary pattern as source and mask that */
        cairo_pattern_t* source = cairo_pop_group(cc);
        cairo_pattern_t* mask = masks[currentMask];
        cairo_set_source(cc, source);
        cairo_mask(cc, mask);
        /* Release temporary pattern */
        cairo_pattern_destroy(source);
    }
}

void termgd::cairoFill(const pGEcontext gc)
{
    /* patternFill overrides fill */
    if(gc->patternFill != R_NilValue)
    {
        CairoPatternFill(gc->patternFill);
    }
    else if(R_ALPHA(gc->fill) > 0)
    {
        cairo_set_antialias(cc, CAIRO_ANTIALIAS_NONE);
        CairoColor(gc->fill);
        cairo_fill_preserve(cc);
        cairo_set_antialias(cc, antialias);
    }
}

void termgd::cairoStroke(const pGEcontext gc)
{
    if(R_ALPHA(gc->col) > 0 && gc->lty != -1)
    {
        CairoColor(gc->col);
        CairoLineType(gc);
        cairo_stroke(cc);
    }
}

void termgd::cairoRectPath(double x0, double y0, double x1, double y1)
{
    cairo_rectangle(cc, x0, y0, x1 - x0, y1 - y0);
}

void termgd::cairoRect(double x0, double y0, double x1, double y1, const pGEcontext gc, int op)
{
    /* solve issue with image(), similar to approach taken in RQuartz_Rect */
    if(R_ALPHA(gc->fill) > 0 && R_ALPHA(gc->col) == 0)
    {
        double ox0 = x0, ox1 = x1, oy0 = y0, oy1 = y1;
        x0 = round(x0);
        x1 = round(x1);
        y0 = round(y0);
        y1 = round(y1);
        if(x0 == x1 && (ox0 != ox1))
            x1 += ox1 - ox0;
        if(y0 == y1 && (oy0 != oy1))
            y1 += oy1 - oy0;
    }

    bool grouping = cairoBegin();
    cairo_new_path(cc);
    cairoRectPath(x0, y0, x1, y1);
    if(op)
    { /* fill */
        cairoFill(gc);
    }
    else
    {
        cairoStroke(gc);
    }
    cairoEnd(grouping);
}

void termgd::Cairo_Rect(double x0, double y0, double x1, double y1, const pGEcontext gc)
{
    if(appending)
    {
        cairoRectPath(x0, y0, x1, y1);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            cairoRect(x0, y0, x1, y1, gc, 1); /* fill */
            cairoRect(x0, y0, x1, y1, gc, 0); /* stroke */
        }
        else if(fill)
        {
            cairoRect(x0, y0, x1, y1, gc, 1);
        }
        else if(stroke)
        {
            cairoRect(x0, y0, x1, y1, gc, 0);
        }
    }
}

void termgd::cairoCirclePath(double x, double y, double r)
{
    /* move to start of circle arc */
    cairo_new_sub_path(cc);
    /* radius 0.5 seems to be visible */
    cairo_arc(cc, x, y, (r > 0.5 ? r : 0.5), 0.0, 2 * M_PI);
}

void termgd::cairoCircle(double x, double y, double r, const pGEcontext gc, int op)
{
    bool grouping = cairoBegin();
    cairo_new_path(cc);
    cairoCirclePath(x, y, r);
    if(op)
    { /* fill */
        cairoFill(gc);
    }
    else
    {
        cairoStroke(gc);
    }
    cairoEnd(grouping);
}

void termgd::Cairo_Circle(double x, double y, double r, const pGEcontext gc)
{
    if(appending)
    {
        cairoCirclePath(x, y, r);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            cairoCircle(x, y, r, gc, 1); /* fill */
            cairoCircle(x, y, r, gc, 0); /* stroke */
        }
        else if(fill)
        {
            cairoCircle(x, y, r, gc, 1);
        }
        else if(stroke)
        {
            cairoCircle(x, y, r, gc, 0);
        }
    }
}

void termgd::cairoLinePath(double x1, double y1, double x2, double y2)
{
    cairo_move_to(cc, x1, y1);
    cairo_line_to(cc, x2, y2);
}

void termgd::cairoLine(double x1, double y1, double x2, double y2, const pGEcontext gc)
{
    bool grouping = cairoBegin();
    cairo_new_path(cc);
    cairoLinePath(x1, y1, x2, y2);
    cairoStroke(gc);
    cairoEnd(grouping);
}

void termgd::Cairo_Line(double x1, double y1, double x2, double y2, const pGEcontext gc)
{
    if(appending)
    {
        cairoLinePath(x1, y1, x2, y2);
    }
    else
    {
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(stroke)
        {
            cairoLine(x1, y1, x2, y2, gc);
        }
    }
}

void termgd::cairoPolylinePath(int n, double* x, double* y)
{
    int i;
    cairo_move_to(cc, x[0], y[0]);
    for(i = 0; i < n; i++)
        cairo_line_to(cc, x[i], y[i]);
}

void termgd::cairoPolyline(int n, double* x, double* y, const pGEcontext gc)
{
    bool grouping = cairoBegin();
    cairo_new_path(cc);
    cairoPolylinePath(n, x, y);
    cairoStroke(gc);
    cairoEnd(grouping);
}

void termgd::Cairo_Polyline(int n, double* x, double* y, const pGEcontext gc)
{
    if(appending)
    {
        cairoPolylinePath(n, x, y);
    }
    else
    {
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(stroke)
        {
            cairoPolyline(n, x, y, gc);
        }
    }
}

void termgd::cairoPolygonPath(int n, double* x, double* y)
{
    int i;
    cairo_move_to(cc, x[0], y[0]);
    for(i = 0; i < n; i++)
        cairo_line_to(cc, x[i], y[i]);
    cairo_close_path(cc);
}

void termgd::cairoPolygon(int n, double* x, double* y, const pGEcontext gc, int op)
{
    bool grouping = cairoBegin();
    cairo_new_path(cc);
    cairoPolygonPath(n, x, y);
    if(op)
    { /* fill */
        cairoFill(gc);
    }
    else
    {
        cairoStroke(gc);
    }
    cairoEnd(grouping);
}

void termgd::Cairo_Polygon(int n, double* x, double* y, const pGEcontext gc)
{
    if(appending)
    {
        cairoPolygonPath(n, x, y);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            cairoPolygon(n, x, y, gc, 1); /* fill */
            cairoPolygon(n, x, y, gc, 0); /* stroke */
        }
        else if(fill)
        {
            cairoPolygon(n, x, y, gc, 1);
        }
        else if(stroke)
        {
            cairoPolygon(n, x, y, gc, 0);
        }
    }
}

void termgd::cairoPathPath(double* x, double* y, int npoly, int* nper)
{
    int i, j, n;
    n = 0;
    for(i = 0; i < npoly; i++)
    {
        cairo_move_to(cc, x[n], y[n]);
        n++;
        for(j = 1; j < nper[i]; j++)
        {
            cairo_line_to(cc, x[n], y[n]);
            n++;
        }
        cairo_close_path(cc);
    }
}

void termgd::cairoPath(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc, int op)
{
    bool grouping = cairoBegin();
    cairo_new_path(cc);
    cairoPathPath(x, y, npoly, nper);
    if(op)
    { /* fill */
        if(winding)
            cairo_set_fill_rule(cc, CAIRO_FILL_RULE_WINDING);
        else
            cairo_set_fill_rule(cc, CAIRO_FILL_RULE_EVEN_ODD);
        cairoFill(gc);
    }
    else
    {
        cairoStroke(gc);
    }
    cairoEnd(grouping);
}

void termgd::Cairo_Path(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc)
{
    if(appending)
    {
        cairoPathPath(x, y, npoly, nper);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            cairoPath(x, y, npoly, nper, winding, gc, 1); /* fill */
            cairoPath(x, y, npoly, nper, winding, gc, 0); /* stroke */
        }
        else if(fill)
        {
            cairoPath(x, y, npoly, nper, winding, gc, 1);
        }
        else if(stroke)
        {
            cairoPath(x, y, npoly, nper, winding, gc, 0);
        }
    }
}

void termgd::Cairo_Raster(unsigned int* raster, int w, int h, double x, double y, double width, double height,
                          double rot, Rboolean interpolate, const pGEcontext)
{
    std::vector<unsigned char> imageData;
    cairo_surface_t* image;

    /*
     * A raster image adds nothing to a clipping path (?)
     */
    if(appending)
        return;

    cairo_save(cc);

    bool grouping = cairoBegin();

    cairo_translate(cc, x, y);
    cairo_rotate(cc, -rot * M_PI / 180);
    cairo_scale(cc, width / w, height / h);
    /* Flip vertical first */
    cairo_translate(cc, 0, h / 2.0);
    cairo_scale(cc, 1, -1);
    cairo_translate(cc, 0, -h / 2.0);

    image = createImageSurface(raster, w, h, imageData);
    cairo_set_source_surface(cc, image, 0, 0);
    if(interpolate==TRUE)
    {
        cairo_pattern_set_filter(cairo_get_source(cc), CAIRO_FILTER_BILINEAR);
        cairo_pattern_set_extend(cairo_get_source(cc), CAIRO_EXTEND_PAD);
    }
    else
    {
        cairo_pattern_set_filter(cairo_get_source(cc), CAIRO_FILTER_NEAREST);
    }

    cairo_new_path(cc);
    cairo_rectangle(cc, 0, 0, w, h);
    cairo_clip(cc);
    cairo_paint(cc);

    cairoEnd(grouping);

    cairo_restore(cc);
    cairo_surface_destroy(image);

}

/*
 ***************************
 * Text (pangocairo)
 ***************************
 */

void termgd::PangoCairo_MetricInfo(int c, const pGEcontext gc, double* ascent, double* descent, double* width)
{
    char str[16];
    int Unicode = mbcslocale;
    PangoFontDescription* desc = PG_getFont(gc, fontscale, basefontfamily.c_str(), symbolfamily.c_str());
    PangoLayout* layout;
    gint iascent, idescent, iwidth;

    if(c == 0)
        c = 77;
    if(c < 0)
    {
        c = -c;
        Unicode = 2;
    }

    if(Unicode)
    {
        Rf_ucstoutf8(str, (unsigned int) c);
    }
    else
    {
        /* Here we assume that c < 256 */
        str[0] = (char) c;
        str[1] = (char) 0;
    }
    layout = PG_layout(desc, cc, str);
    PG_text_extents(cc, layout, nullptr, nullptr, &iwidth, &iascent, &idescent, 1);
    g_object_unref(layout);
    pango_font_description_free(desc);
    *ascent = iascent;
    *descent = idescent;
    *width = iwidth;
}

double termgd::PangoCairo_StrWidth(const char* str, const pGEcontext gc)
{
    gint width;

    if(!g_utf8_validate(str, -1, nullptr))
        cpp11::stop("invalid string in PangoCairo_Text");
    PangoFontDescription* desc = PG_getFont(gc, fontscale, basefontfamily.c_str(), symbolfamily.c_str());
    PangoLayout* layout = PG_layout(desc, cc, str);

    PG_text_extents(cc, layout, nullptr, nullptr, &width, nullptr, nullptr, 0);
    g_object_unref(layout);
    pango_font_description_free(desc);
    return (double) width;
}

void termgd::PangoCairo_Text(double x, double y, const char* str, double rot, double hadj, const pGEcontext gc)
{
    if(!g_utf8_validate(str, -1, nullptr))
        cpp11::stop("invalid string in PangoCairo_Text");

    if(R_ALPHA(gc->col) > 0 || appending)
    {
        gint ascent, lbearing, width;
        PangoLayout* layout;
        PangoFontDescription* desc = PG_getFont(gc, fontscale, basefontfamily.c_str(), symbolfamily.c_str());
        cairo_save(cc);

        bool grouping = cairoBegin();

        layout = PG_layout(desc, cc, str);
        PG_text_extents(cc, layout, &lbearing, nullptr, &width, &ascent, nullptr, 0);
        cairo_move_to(cc, x, y);
        if(rot != 0.0)
            cairo_rotate(cc, -rot / 180. * M_PI);
        /* pango has a coord system at top left */
        cairo_rel_move_to(cc, -lbearing - width * hadj, -ascent);

        if(!appending)
        {
            CairoColor(gc->col);
            pango_cairo_show_layout(cc, layout);
        }
        else
        {
            pango_cairo_layout_path(cc, layout);
        }

        cairoEnd(grouping);

        cairo_restore(cc);
        g_object_unref(layout);
        pango_font_description_free(desc);
    }
}

/*
 ***************************
 * Stroking and filling paths
 ***************************
 */

void termgd::CairoStrokePath(SEXP path, const pGEcontext gc)
{
    bool grouping = false;

    if(!appending)
    {
        grouping = cairoBegin();
    }

    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the path function to build the path */
    play(path);
    /* Decrement the "appending" count */
    appending--;
    /* Stroke the path */

    if(!appending)
    {
        if(R_ALPHA(gc->col) > 0 && gc->lty != -1)
        {
            cairoStroke(gc);
        }
        cairoEnd(grouping);
    }
}

void termgd::Cairo_Stroke(SEXP path, const pGEcontext gc)
{
    CairoStrokePath(path, gc);
}

void termgd::CairoFillPath(SEXP path, int rule, const pGEcontext gc)
{
    bool grouping = false;

    if(!appending)
    {
        grouping = cairoBegin();
    }

    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the path function to build the path */
    play(path);
    /* Decrement the "appending" count */
    appending--;
    /* Fill the path */

    if(!appending)
    {
        /* patternFill overrides fill */
        if(gc->patternFill != R_NilValue || R_ALPHA(gc->fill) > 0)
        {
            switch(rule)
            {
                case R_GE_nonZeroWindingRule: cairo_set_fill_rule(cc, CAIRO_FILL_RULE_WINDING); break;
                case R_GE_evenOddRule: cairo_set_fill_rule(cc, CAIRO_FILL_RULE_EVEN_ODD); break;
            }
            cairoFill(gc);
        }
        cairoEnd(grouping);
    }
}

void termgd::Cairo_Fill(SEXP path, int rule, const pGEcontext gc)
{
    CairoFillPath(path, rule, gc);
}

void termgd::CairoFillStrokePath(SEXP path)
{
    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the path function to build the path */
    play(path);
    /* Decrement the "appending" count */
    appending--;
}

void termgd::CairoFillStroke(SEXP path, int, const pGEcontext gc, int op)
{
    bool grouping = cairoBegin();
    CairoFillStrokePath(path);
    if(op)
    { /* fill */
        cairoFill(gc);
    }
    else
    {
        cairoStroke(gc);
    }
    cairoEnd(grouping);
}

void termgd::Cairo_FillStroke(SEXP path, int rule, const pGEcontext gc)
{
    if(appending)
    {
        CairoFillStrokePath(path);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill)
        {
            switch(rule)
            {
                case R_GE_nonZeroWindingRule: cairo_set_fill_rule(cc, CAIRO_FILL_RULE_WINDING); break;
                case R_GE_evenOddRule: cairo_set_fill_rule(cc, CAIRO_FILL_RULE_EVEN_ODD); break;
            }
        }
        if(fill && stroke)
        {
            CairoFillStroke(path, rule, gc, 1);
            CairoFillStroke(path, rule, gc, 0);
        }
        else if(fill)
        {
            CairoFillStroke(path, rule, gc, 1);
        }
        else if(stroke)
        {
            CairoFillStroke(path, rule, gc, 0);
        }
    }
}

/*
 ***************************
 * Typesetting
 ***************************
 */

void termgd::Cairo_Glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int colour, double rot)
{
    int i;
    bool grouping = false;

    if(!appending)
    {
        grouping = cairoBegin();
    }

    double weight = R_GE_glyphFontWeight(font);
    int style = R_GE_glyphFontStyle(font);
    cairo_font_weight_t wt;
    cairo_font_slant_t sl;
    if(weight > 400)
    {
        wt = CAIRO_FONT_WEIGHT_BOLD;
    }
    else
    {
        wt = CAIRO_FONT_WEIGHT_NORMAL;
    }
    if(style == R_GE_text_style_normal)
    {
        sl = CAIRO_FONT_SLANT_NORMAL;
    }
    else
    {
        sl = CAIRO_FONT_SLANT_ITALIC;
    }

    cairo_font_face_t* cairo_face = nullptr;
    FcPattern* pattern = FcPatternBuild(nullptr, FC_FILE, FcTypeString, R_GE_glyphFontFile(font), FC_INDEX,
                                        FcTypeInteger, R_GE_glyphFontIndex(font), nullptr);
    cairo_face = cairo_ft_font_face_create_for_pattern(pattern);
    FcPatternDestroy(pattern);
    if(cairo_face && cairo_font_face_status(cairo_face) == CAIRO_STATUS_SUCCESS)
    {
        cairo_set_font_face(cc, cairo_face);
    }
    else
    {
        cpp11::warning("Font file not found; matching font family and face");
        cairo_select_font_face(cc, R_GE_glyphFontFamily(font), sl, wt);
    }
    /* Text size (in "points") MUST match the scale of the glyph
     * location (in "bigpts").  The latter depends on device dpi.
     */
    cairo_set_font_size(cc, size / (72 * ipr));

    /* Apply font variations, if any */
    int numVar = R_GE_glyphFontNumVar(font);
    if(numVar > 0)
    {
        applyFontVar(cc, cairo_face, font, numVar);
    }

    for(i = 0; i < n; i++)
    {

        if(rot != 0.0)
        {
            cairo_save(cc);
            cairo_translate(cc, x[i], y[i]);
            cairo_rotate(cc, -rot / 180. * M_PI);
            cairo_translate(cc, -x[i], -y[i]);
        }

        cairo_glyph_t cairoGlyph;
        cairoGlyph.index = glyphs[i];
        cairoGlyph.x = x[i];
        cairoGlyph.y = y[i];
        if(!appending)
        {
            CairoColor(colour);
            cairo_show_glyphs(cc, &cairoGlyph, 1);
        }
        else
        {
            cairo_glyph_path(cc, &cairoGlyph, 1);
        }

        if(rot != 0.0)
        {
            cairo_restore(cc);
        }
    }

    /* the context holds its own reference */
    cairo_font_face_destroy(cairo_face);

    if(!appending)
    {
        cairoEnd(grouping);
    }
}

// ---------------------------------------------------------------------------
// R entry points (registered by cpp11)
// ---------------------------------------------------------------------------

[[cpp11::register]] void termgd_open_(int width, int height, double pointsize, cpp11::sexp bg, int res,
                                      int antialias, std::string family, std::string symbolfamily,
                                      std::string protocol)
{
    IC();
    if(width <= 0)
        cpp11::stop("invalid 'width' argument");
    if(height <= 0)
        cpp11::stop("invalid 'height' argument");
    if(pointsize <= 0)
        cpp11::stop("invalid 'pointsize' argument");

    GfxProtocol proto = GfxProtocol::kitty;
    if(protocol == "iterm2")
        proto = GfxProtocol::iterm2;
    else if(protocol == "sixel")
        proto = GfxProtocol::sixel;
    else if(protocol != "kitty")
        cpp11::stop("invalid 'protocol' argument");

    int bgcolor = RGBpar(bg, 0);

    R_GE_checkVersionOrDie(R_GE_version);
    R_CheckDeviceAvailable();

    IC(width, height, pointsize, protocol, bgcolor);
    IC(R_GE_version);

    /* cpp11::stop() throws: keep exceptions inside the interrupt-suspended section and rethrow after it */
    std::exception_ptr failure;
    BEGIN_SUSPEND_INTERRUPTS
    {
        try
        {
            std::unique_ptr<DevDesc, decltype(&free)> dev(static_cast<pDevDesc>(calloc(1, sizeof(DevDesc))), free);
            IC(dev);

            if(!dev)
                cpp11::stop("unable to allocate the device");
            auto termgd_device = std::make_unique<termgd>(width, height, pointsize, bgcolor,
                                                          res, antialias, family,
                                                          symbolfamily, proto);
            IC(termgd_device);

            if(!termgd_device->open(dev.get()))
                cpp11::stop("unable to start device 'termgd'");

            /* from here the device is owned by R, and the termgd object by the device (see closeDevice) */
            pGEDevDesc gdd = GEcreateDevDesc(dev.release());
            auto raw_ptr = termgd_device.release();
            GEaddDevice2(gdd, "termgd");
            IC(gdd, raw_ptr);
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
    pDevDesc dd = GEcurrentDevice()->dev;
    if(dd->close != closeDevice)
        cpp11::stop("the current device is not a termgd device");
    self(dd)->show_plot();
}
