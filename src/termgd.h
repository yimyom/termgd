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
#include <Rinternals.h>
#include <R_ext/GraphicsEngine.h>

#include <cairo/cairo.h>
#include <pango/pangocairo.h>

// glib defines TRUE/FALSE as macros, which would hide R's Rboolean enumerators
#undef TRUE
#undef FALSE

#include "gfxterm/gfxterm.h"

/// Terminal graphics protocol used to display the plots
enum class GfxProtocol { kitty, iterm2, sixel };

class termgd
{
    public:
        termgd(int width, int height, double pointsize, int bg, int res, int antialias,
               std::string family, std::string symbolfamily, GfxProtocol protocol);
        ~termgd();

        termgd(const termgd&) = delete;
        termgd& operator=(const termgd&) = delete;

        /// Fill in the R device structure; returns false if Cairo failed
        bool open(pDevDesc dd);
        /// Send the current surface to the terminal
        void show_plot();
        /// Show the surface only if it changed since it was last displayed
        void flush();

    private:
        // ---- R device callbacks (the pDevDesc argument is dropped) ----
        void Cairo_Size(double* left, double* right, double* bottom, double* top);
        void Cairo_Mode(int mode);
        void Cairo_NewPage(const pGEcontext gc);
        void Cairo_Clip(double x0, double x1, double y0, double y1);
        void Cairo_Rect(double x0, double y0, double x1, double y1, const pGEcontext gc);
        void Cairo_Circle(double x, double y, double r, const pGEcontext gc);
        void Cairo_Line(double x1, double y1, double x2, double y2, const pGEcontext gc);
        void Cairo_Polyline(int n, double* x, double* y, const pGEcontext gc);
        void Cairo_Polygon(int n, double* x, double* y, const pGEcontext gc);
        void Cairo_Path(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc);
        void Cairo_Raster(unsigned int* raster, int w, int h, double x, double y, double width, double height,
                          double rot, Rboolean interpolate, const pGEcontext gc);
        void PangoCairo_MetricInfo(int c, const pGEcontext gc, double* ascent, double* descent, double* width);
        double PangoCairo_StrWidth(const char* str, const pGEcontext gc);
        void PangoCairo_Text(double x, double y, const char* str, double rot, double hadj, const pGEcontext gc);
        SEXP Cairo_SetPattern(SEXP pattern);
        void Cairo_ReleasePattern(SEXP ref);
        SEXP Cairo_SetClipPath(SEXP path, SEXP ref);
        void Cairo_ReleaseClipPath(SEXP ref);
        SEXP Cairo_SetMask(SEXP mask, SEXP ref);
        void Cairo_ReleaseMask(SEXP ref);
        SEXP Cairo_DefineGroup(SEXP source, int op, SEXP destination);
        void Cairo_UseGroup(SEXP ref, SEXP trans);
        void Cairo_ReleaseGroup(SEXP ref);
        void Cairo_Stroke(SEXP path, const pGEcontext gc);
        void Cairo_Fill(SEXP path, int rule, const pGEcontext gc);
        void Cairo_FillStroke(SEXP path, int rule, const pGEcontext gc);
        void Cairo_Glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int colour, double rot);

        // ---- drawing helpers ----
        void play(SEXP fn);
        void CairoColor(unsigned int col);
        void CairoLineType(const pGEcontext gc);
        bool implicitGroup();
        bool cairoBegin();
        void cairoEnd(bool grouping);
        void cairoFill(const pGEcontext gc);
        void cairoStroke(const pGEcontext gc);

        void cairoRectPath(double x0, double y0, double x1, double y1);
        void cairoRect(double x0, double y0, double x1, double y1, const pGEcontext gc, int op);
        void cairoCirclePath(double x, double y, double r);
        void cairoCircle(double x, double y, double r, const pGEcontext gc, int op);
        void cairoLinePath(double x1, double y1, double x2, double y2);
        void cairoLine(double x1, double y1, double x2, double y2, const pGEcontext gc);
        void cairoPolylinePath(int n, double* x, double* y);
        void cairoPolyline(int n, double* x, double* y, const pGEcontext gc);
        void cairoPolygonPath(int n, double* x, double* y);
        void cairoPolygon(int n, double* x, double* y, const pGEcontext gc, int op);
        void cairoPathPath(double* x, double* y, int npoly, int* nper);
        void cairoPath(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc, int op);

        // ---- patterns, clipping paths, masks, groups ----
        cairo_pattern_t* CairoTilingPattern(SEXP pattern);
        cairo_pattern_t* CairoCreatePattern(SEXP pattern);
        void CairoPatternFill(SEXP ref);
        cairo_path_t* CairoCreateClipPath(SEXP clipPath);
        void CairoReuseClipPath(cairo_path_t* cairo_clippath);
        cairo_pattern_t* CairoCreateMask(SEXP mask);
        cairo_pattern_t* CairoCreateGroup(SEXP src, int op, SEXP dst);
        void CairoStrokePath(SEXP path, const pGEcontext gc);
        void CairoFillPath(SEXP path, int rule, const pGEcontext gc);
        void CairoFillStrokePath(SEXP path);
        void CairoFillStroke(SEXP path, int rule, const pGEcontext gc, int op);

        // ---- terminal display ----
        void present(bool again);

        // ---- Cairo state ----
        int windowWidth;
        int windowHeight;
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
        std::vector<cairo_path_t*> clippaths;
        std::vector<cairo_pattern_t*> masks;
        std::vector<cairo_pattern_t*> groups;
        cairo_pattern_t* nullGroup = nullptr;
        int currentMask = -1;
        int currentGroup = -1;
        int appending = 0;

        // ---- terminal state ----
        GfxProtocol protocol;
        std::unique_ptr<TerminalGraphics> gfx;
        std::string callback_name;
        uint32_t image_id = 0;
        bool dirty = false;   ///< surface changed since last display
        bool placed = false;  ///< current page already has an image on screen (kitty updates in place)
};
