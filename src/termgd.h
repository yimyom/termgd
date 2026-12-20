/*
 *  termgd: an R graphics device displaying plots in the terminal
 *
 *  The drawing code is derived from the Cairo device of R:
 *  Copyright (C) 1997--2025  R Core Team, GPL (>= 2).
 */

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#ifndef R_NO_REMAP
#define R_NO_REMAP
#endif
#ifndef STRICT_R_HEADERS
#define STRICT_R_HEADERS
#endif
#include <cpp11.hpp>
#include <Rinternals.h>
#include <R_ext/GraphicsEngine.h>

#include <cairo/cairo.h>
#include <pango/pangocairo.h>
#define USING_R
#include "gfxterm/gfxterm.h"

// glib defines TRUE/FALSE as macros, which would hide R's Rboolean enumerators
#undef TRUE
#undef FALSE

#pragma once

class ImageIdSingleton
{
  public:
    // Get the single instance
    static ImageIdSingleton &instance()
    {
        static ImageIdSingleton instance;
        return instance;
    }

    // Get next unique id
    int next()
    {
        return image_id++;
    }

    // Optional: peek at the current value without incrementing
    int current() const
    {
        return image_id;
    }

    // Optional: reset (useful for testing or package unload)
    void reset()
    {
        image_id = 0;
    }

  private:
    ImageIdSingleton() = default; // private constructor
    ImageIdSingleton(const ImageIdSingleton &) = delete;
    ImageIdSingleton &operator=(const ImageIdSingleton &) = delete;

    uint32_t image_id = 0;
};


class termgd;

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
enum class DevArg {last, first, none};

template<auto Method, DevArg Pos = DevArg::last>
struct Bind;

template<typename R, typename... Args, R (termgd::*Method)(Args...)>
struct Bind<Method, DevArg::last>
{
    static R call(Args... args, pDevDesc dd)
    {
        return guarded([&]() -> R { return (static_cast<termgd*>(dd->deviceSpecific)->*Method)(args...); });
    }
};

template<typename R, typename... Args, R (termgd::*Method)(Args...)>
struct Bind<Method, DevArg::first>
{
    static R call(pDevDesc dd, Args... args)
    {
        return guarded([&]() -> R { return (static_cast<termgd*>(dd->deviceSpecific)->*Method)(args...); });
    }
};

template<typename R, typename... Args, R (termgd::*Method)(Args...)>
struct Bind<Method, DevArg::none>
{
    static R call(Args... args)
    {
        return guarded([&]() -> R { });
    }
};

/// Index of the first free slot of a resource table (the table grows if full)
template <typename T> int newIndex(std::vector<T*>& table)
{
    for(size_t i = 0; i < table.size(); i++)
        if(table[i] == nullptr)
            return static_cast<int>(i);
    table.push_back(nullptr);
    return static_cast<int>(table.size() - 1);
}

// ----------------------------------------------------------------
// Misc.
// ----------------------------------------------------------------

void CairoCol(unsigned int col, double* R, double* G, double* B);
cairo_extend_t CairoExtend(int extend);
cairo_pattern_t* CairoLinearGradient(SEXP gradient);
cairo_pattern_t* CairoRadialGradient(SEXP gradient);
cairo_operator_t CairoOperator(int op);
cairo_surface_t* createImageSurface(unsigned int* raster, int w, int h, std::vector<unsigned char>& imageData);
PangoFontDescription* PG_getFont(const pGEcontext gc, double fs, const char* family, const char* symbolfamily);
PangoLayout* PG_layout(PangoFontDescription* desc, cairo_t* cc, const char* str);
void PG_text_extents(cairo_t*, PangoLayout* layout, gint* lbearing, gint* rbearing, gint* width, gint* ascent, gint* descent, int ink);
void applyFontVar(cairo_t* cc, cairo_font_face_t* cairo_face, SEXP font, int num_var);

// ----------------------------------------------------------------
// Device main class
// ----------------------------------------------------------------

class termgd
{
    public:
        termgd(int width, int height, double pointsize, int bg, int res,
               std::string antialias, std::string family, std::string symbolfamily,
               std::string protocol);
        virtual ~termgd();

        termgd(const termgd&) = delete;
        termgd& operator=(const termgd&) = delete;

        /// Fill in the R device structure; returns false if Cairo failed
        bool open(pDevDesc dd);
        void increase_image_id();
        std::tuple<int,int> get_size();

        void display();

    private:
        Rboolean on_task_done(SEXP expr, SEXP value, Rboolean succeeded, Rboolean visible);
        static Rboolean C_on_task_done(SEXP expr, SEXP value, Rboolean succeeded, Rboolean visible, void * data);

        void activate();
        void circle(double x, double y, double r, const pGEcontext gc);
        void clip(double x0, double x1, double y0, double y1);
        void close();
        void deactivate();
        Rboolean locator(double* x, double* y);
        void line(double x1, double y1, double x2, double y2, const pGEcontext gc);
        void metric_info(int c, const pGEcontext gc, double* ascent, double* descent, double* width);
        void mode(int mode);
        void new_page(const pGEcontext gc);
        void polygon(int n, double* x, double* y, const pGEcontext gc);
        void polyline(int n, double* x, double* y, const pGEcontext gc);
        void rect(double x0, double y0, double x1, double y1, const pGEcontext gc);
        void path(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc);
        void raster(unsigned int* raster, int w, int h, double x, double y, double width, double height, double rot, Rboolean interpolate, const pGEcontext gc);
        SEXP cap();
        void size(double* left, double* right, double* bottom, double* top);
        double str_width(const char* str, const pGEcontext gc);
        void text(double x, double y, const char* str, double rot, double hadj, const pGEcontext gc);
        void on_exit();
        Rboolean new_frame_confirm();
        void event_helper(int code);
        int hold_flush(int level);
        SEXP set_pattern(SEXP pattern);
        void release_pattern(SEXP ref);
        SEXP set_clip_path(SEXP path, SEXP ref);
        void release_clip_path(SEXP ref);
        SEXP set_mask(SEXP mask, SEXP ref);
        void release_mask(SEXP ref);
        SEXP define_group(SEXP source, int op, SEXP destination);
        void use_group(SEXP ref, SEXP trans);
        void release_group(SEXP ref);
        void stroke(SEXP path, const pGEcontext gc);
        void fill(SEXP path, int rule, const pGEcontext gc);
        void fill_stroke(SEXP path, int rule, const pGEcontext gc);
        static SEXP capabilities(SEXP capabilities);
        void glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int colour, double rot);

        // Cairo functions
        void Cairo_color(unsigned int col);
        void Cairo_line_type(const pGEcontext gc);
        bool Cairo_begin();
        void Cairo_end(bool grouping);
        void Cairo_fill(const pGEcontext gc);
        void Cairo_stroke(const pGEcontext gc);
        void Cairo_rect(double x0, double y0, double x1, double y1, const pGEcontext gc, int op);
        void Cairo_circle(double x, double y, double r, const pGEcontext gc, int op);
        void Cairo_polyline_path(int n, double* x, double* y);
        void Cairo_polygon_path(int n, double* x, double* y);
        void Cairo_polygon(int n, double* x, double* y, const pGEcontext gc, int op);
        void Cairo_path_path(double* x, double* y, int npoly, int* nper);
        void Cairo_path(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc, int op);
        cairo_path_t* Cairo_create_clip_path(SEXP clipPath);
        cairo_pattern_t* Cairo_create_mask(SEXP mask);
        cairo_pattern_t* Cairo_create_group(SEXP src, int op, SEXP dst);
        void Cairo_fill_stroke_path(SEXP path);
        void Cairo_fill_stroke(SEXP path, int rule, const pGEcontext gc, int op);

        int plot_width;
        int plot_height;
        int bg;
        double startps;
        double fontscale;
        double lwdscale;
        double ipr;
        cairo_antialias_t antialias;
        std::string basefontfamily;
        std::string symbolfamily;

        cairo_t* cc = nullptr;
        cairo_surface_t* cs = nullptr;
        std::vector<cairo_pattern_t*> patterns;
        std::vector<cairo_path_t*> clip_paths;
        std::vector<cairo_pattern_t*> masks;
        std::vector<cairo_pattern_t*> groups;
        cairo_pattern_t* null_group = nullptr;
        int current_mask = -1;
        int current_group = -1;
        int appending = 0;

        // ---- terminal state ----
        int hold_level = 0;
        uint32_t image_id = ImageIdSingleton::instance().next();

        bool activated = false;
        bool surface_has_changed = false;

        std::string protocol; // chosen protocol (kitty, iterm2 or sixel)
        std::unique_ptr<TerminalGraphics> gfx;
        std::string callback_name;
};
