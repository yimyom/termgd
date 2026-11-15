/*
 *  termgd: an R graphics device displaying plots in the terminal
 *
 *  The drawing code is derived from the Cairo device of R (cairoBM.c, cairoFns.c):
 *  Copyright (C) 1997--2025  R Core Team, GPL (>= 2).
 */

#include "termgd.h"
#include <cairo-ft.h>
#include <fontconfig/fontconfig.h>
#include "icecream.hpp"

void termgd::activate()
{
    IC();
}

void termgd::circle(double x, double y, double r, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        /* move to start of circle arc */
        cairo_new_sub_path(cc);
        /* radius 0.5 seems to be visible */
        cairo_arc(cc, x, y, (r > 0.5 ? r : 0.5), 0.0, 2 * M_PI);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            Cairo_circle(x, y, r, gc, 1); /* fill */
            Cairo_circle(x, y, r, gc, 0); /* stroke */
        }
        else if(fill)
        {
            Cairo_circle(x, y, r, gc, 1);
        }
        else if(stroke)
        {
            Cairo_circle(x, y, r, gc, 0);
        }
    }
}

void termgd::clip(double x0, double x1, double y0, double y1)
{
    IC();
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

void termgd::deactivate()
{
    IC();
}

Rboolean termgd::locator(double* x, double* y)
{
    IC();
}

void termgd::line(double x1, double y1, double x2, double y2, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        cairo_move_to(cc, x1, y1);
        cairo_line_to(cc, x2, y2);
    }
    else
    {
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(stroke)
        {
            bool grouping = Cairo_begin();
            cairo_new_path(cc);

            cairo_move_to(cc, x1, y1);
            cairo_line_to(cc, x2, y2);

            Cairo_stroke(gc);
            Cairo_end(grouping);
        }
    }
}

void termgd::metric_info(int c, const pGEcontext gc, double* ascent, double* descent, double* width)
{
    IC();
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

void termgd::polygon(int n, double* x, double* y, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        Cairo_polygon_path(n, x, y);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            Cairo_polygon(n, x, y, gc, 1); /* fill */
            Cairo_polygon(n, x, y, gc, 0); /* stroke */
        }
        else if(fill)
        {
            Cairo_polygon(n, x, y, gc, 1);
        }
        else if(stroke)
        {
            Cairo_polygon(n, x, y, gc, 0);
        }
    }
}

void termgd::polyline(int n, double* x, double* y, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        Cairo_polyline_path(n, x, y);
    }
    else
    {
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(stroke)
        {
            bool grouping = Cairo_begin();
            cairo_new_path(cc);
            Cairo_polyline_path(n, x, y);
            Cairo_stroke(gc);
            Cairo_end(grouping);
        }
    }
}

void termgd::rect(double x0, double y0, double x1, double y1, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        cairo_rectangle(cc, x0, y0, x1 - x0, y1 - y0);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            Cairo_rect(x0, y0, x1, y1, gc, 1); /* fill */
            Cairo_rect(x0, y0, x1, y1, gc, 0); /* stroke */
        }
        else if(fill)
        {
            Cairo_rect(x0, y0, x1, y1, gc, 1);
        }
        else if(stroke)
        {
            Cairo_rect(x0, y0, x1, y1, gc, 0);
        }
    }
}

void termgd::path(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        Cairo_path_path(x, y, npoly, nper);
    }
    else
    {
        bool fill = (gc->patternFill != R_NilValue) || (R_ALPHA(gc->fill) > 0);
        bool stroke = (R_ALPHA(gc->col) > 0 && gc->lty != -1);
        if(fill && stroke)
        {
            Cairo_path(x, y, npoly, nper, winding, gc, 1); /* fill */
            Cairo_path(x, y, npoly, nper, winding, gc, 0); /* stroke */
        }
        else if(fill)
        {
            Cairo_path(x, y, npoly, nper, winding, gc, 1);
        }
        else if(stroke)
        {
            Cairo_path(x, y, npoly, nper, winding, gc, 0);
        }
    }
}

void termgd::raster(unsigned int* raster, int w, int h, double x, double y, double width, double height,
                          double rot, Rboolean interpolate, const pGEcontext)
{
    IC();
    std::vector<unsigned char> imageData;
    cairo_surface_t* image;

    /*
     * A raster image adds nothing to a clipping path (?)
     */
    if(appending)
        return;

    cairo_save(cc);

    bool grouping = Cairo_begin();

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

    Cairo_end(grouping);

    cairo_restore(cc);
    cairo_surface_destroy(image);

}

SEXP termgd::cap()
{
    IC();
}

void termgd::size(double* left, double* right, double* bottom, double* top)
{
    IC();
    *left = 0.0;
    *right = windowWidth;
    *bottom = windowHeight;
    *top = 0.0;
}

double termgd::str_width(const char* str, const pGEcontext gc)
{
    IC();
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

void termgd::text(double x, double y, const char* str, double rot, double hadj, const pGEcontext gc)
{
    IC();
    if(!g_utf8_validate(str, -1, nullptr))
        cpp11::stop("invalid string in PangoCairo_Text");

    if(R_ALPHA(gc->col) > 0 || appending)
    {
        gint ascent, lbearing, width;
        PangoLayout* layout;
        PangoFontDescription* desc = PG_getFont(gc, fontscale, basefontfamily.c_str(), symbolfamily.c_str());
        cairo_save(cc);

        bool grouping = Cairo_begin();

        layout = PG_layout(desc, cc, str);
        PG_text_extents(cc, layout, &lbearing, nullptr, &width, &ascent, nullptr, 0);
        cairo_move_to(cc, x, y);
        if(rot != 0.0)
            cairo_rotate(cc, -rot / 180. * M_PI);
        /* pango has a coord system at top left */
        cairo_rel_move_to(cc, -lbearing - width * hadj, -ascent);

        if(!appending)
        {
            Cairo_color(gc->col);
            pango_cairo_show_layout(cc, layout);
        }
        else
        {
            pango_cairo_layout_path(cc, layout);
        }

        Cairo_end(grouping);

        cairo_restore(cc);
        g_object_unref(layout);
        pango_font_description_free(desc);
    }
}

void termgd::on_exit()
{
    IC();
}

Rboolean termgd::new_frame_confirm()
{
    IC();
}

void termgd::event_helper(int code)
{
    IC();
}

int termgd::hold_flush(int level)
{
    IC();
}

SEXP termgd::set_pattern(SEXP pattern)
{
    IC();
    int index = newIndex(patterns);
    if(index >= 0)
    {
        cairo_pattern_t* cairo_pattern = nullptr;
        switch(R_GE_patternType(pattern))
        {
            case R_GE_linearGradientPattern:
            {
                cairo_pattern = CairoLinearGradient(pattern);
                break;
            }
            case R_GE_radialGradientPattern:
            {
                cairo_pattern = CairoRadialGradient(pattern);
                break;
            }
            case R_GE_tilingPattern:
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
                cpp11::function{R_GE_tilingPatternFunction(pattern)}();
                /* Close group and return resulting pattern */
                cairo_tiling = cairo_pop_group(cc);
                /* Scale the pattern to its proper size */
                cairo_matrix_init_identity(&tm);
                cairo_matrix_scale(&tm, windowWidth / R_GE_tilingPatternWidth(pattern),
                                   windowHeight / R_GE_tilingPatternHeight(pattern));
                cairo_matrix_translate(&tm, -R_GE_tilingPatternX(pattern), -R_GE_tilingPatternY(pattern));
                cairo_pattern_set_matrix(cairo_tiling, &tm);
                cairo_pattern_set_extend(cairo_tiling, CairoExtend(R_GE_tilingPatternExtend(pattern)));

                cairo_pattern = cairo_tiling;
                break;
            }
        }
        patterns[index] = cairo_pattern;
    }
    cpp11::writable::integers ref{index};
    return ref;
}

void termgd::release_pattern(SEXP ref)
{
    IC();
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

SEXP termgd::set_clip_path(SEXP path, SEXP ref)
{
    IC();
    cairo_path_t* cairo_clippath;
    cpp11::sexp newref = R_NilValue;

    if(ref == R_NilValue)
    {
        /* Must generate new ref */
        int index = newIndex(clip_paths);
        /* Create this clipping path */
        cairo_clippath = Cairo_create_clip_path(path);
        clip_paths[index] = cairo_clippath;
        newref = cpp11::writable::integers{index};
    }
    else
    {
        /* Reuse indexed clip path */
        int index = cpp11::integers(ref)[0];
        if(clip_paths[index])
        {
            // re-use clip path
            cairo_path_t* cairo_clippath = clip_paths[index];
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
        else
        {
            /* BUT if index clip path does not exist, create a new one */
            cairo_clippath = Cairo_create_clip_path(path);
            clip_paths[index] = cairo_clippath;
            cpp11::warning("Attempt to reuse non-existent clipping path");
        }
    }

    return newref;
}

void termgd::release_clip_path(SEXP ref)
{
    IC();
    /* NULL means release all clipping paths */
    if(ref == R_NilValue)
    {
        for(auto& c : clip_paths)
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
            if(clip_paths[index])
            {
                cairo_path_destroy(clip_paths[index]);
                clip_paths[index] = nullptr;
            }
            else
            {
                cpp11::warning("Attempt to release non-existent clipping path");
            }
        }
    }
}

SEXP termgd::set_mask(SEXP mask, SEXP ref)
{
    IC();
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
            cairo_mask = Cairo_create_mask(mask);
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
                cairo_mask = Cairo_create_mask(mask);
                masks[index] = cairo_mask;
            }
        }
        newref = cpp11::writable::integers{index};
    }

    current_mask = index;

    return newref;
}

void termgd::release_mask(SEXP ref)
{
    IC();
    /* NULL means release all masks */
    if(ref == R_NilValue)
    {
        for(auto& m : masks)
            if(m != nullptr)
            {
                cairo_pattern_destroy(m);
                m = nullptr;
            }
        current_mask = -1;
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

SEXP termgd::define_group(SEXP src, int op, SEXP dst)
{
    IC();
    cairo_pattern_t* cairo_group;

    /* Create a new group */
    int index = newIndex(groups);
    /* Place temporary hold on this slot in case of group within group */
    groups[index] = null_group;
    int savedGroup = current_group;
    current_group = index;
    cairo_group = Cairo_create_group(src, op, dst);
    current_group = savedGroup;
    groups[index] = cairo_group;

    cpp11::writable::integers ref{index};
    return ref;
}

void termgd::use_group(SEXP ref, SEXP trans)
{
    IC();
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
        grouping = Cairo_begin();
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
        Cairo_end(grouping);
    }
}

void termgd::release_group(SEXP ref)
{
    IC();
    /* NULL means release all groups */
    if(ref == R_NilValue)
    {
        for(auto& g : groups)
            if(g != nullptr && g != null_group)
            {
                cairo_pattern_destroy(g);
                g = nullptr;
            }
        current_group = -1;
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

void termgd::stroke(SEXP path, const pGEcontext gc)
{
    IC();
    bool grouping = false;

    if(!appending)
    {
        grouping = Cairo_begin();
    }

    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the path function to build the path */
    cpp11::function{path}();
    /* Decrement the "appending" count */
    appending--;
    /* Stroke the path */

    if(!appending)
    {
        if(R_ALPHA(gc->col) > 0 && gc->lty != -1)
        {
            Cairo_stroke(gc);
        }
        Cairo_end(grouping);
    }
}

void termgd::fill(SEXP path, int rule, const pGEcontext gc)
{
    IC();
    bool grouping = false;

    if(!appending)
    {
        grouping = Cairo_begin();
    }

    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the path function to build the path */
    cpp11::function{path}();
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
            Cairo_fill(gc);
        }
        Cairo_end(grouping);
    }
}

void termgd::fill_stroke(SEXP path, int rule, const pGEcontext gc)
{
    IC();
    if(appending)
    {
        Cairo_fill_stroke_path(path);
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
            Cairo_fill_stroke(path, rule, gc, 1);
            Cairo_fill_stroke(path, rule, gc, 0);
        }
        else if(fill)
        {
            Cairo_fill_stroke(path, rule, gc, 1);
        }
        else if(stroke)
        {
            Cairo_fill_stroke(path, rule, gc, 0);
        }
    }
}

SEXP termgd::capabilities(SEXP capabilities)
{
    IC();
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

void termgd::glyph(int n, int* glyphs, double* x, double* y, SEXP font, double size, int colour, double rot)
{
    IC();
    int i;
    bool grouping = false;

    if(!appending)
    {
        grouping = Cairo_begin();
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
            Cairo_color(colour);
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
        Cairo_end(grouping);
    }
}

/*
 ***************************
 * Cairo functions
 ***************************
 */

void termgd::Cairo_color(unsigned int col)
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

cairo_path_t* termgd::Cairo_create_clip_path(SEXP clipPath)
{
    cairo_path_t* cairo_clippath;
    /* Save the current path */
    cairo_path_t* cairo_saved_path = cairo_copy_path(cc);
    /* Increment the "appending" count */
    appending++;
    /* Clear the current path */
    cairo_new_path(cc);
    /* Play the clipPath function to build the clipping path */
    cpp11::function{clipPath}();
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

cairo_pattern_t* termgd::Cairo_create_mask(SEXP mask)
{
    /* Start new group - drawing is redirected to this group */
    cairo_push_group(cc);
    /* Start with "over" operator */
    cairo_set_operator(cc, CAIRO_OPERATOR_OVER);
    /* Play the mask function to build the mask */
    cpp11::function{mask}();
    /* Close group and return resulting mask */
    return cairo_pop_group(cc);
}

cairo_pattern_t* termgd::Cairo_create_group(SEXP src, int op, SEXP dst)
{
    cairo_pattern_t* cairo_group;

    /* Start new group - drawing is redirected to this group */
    cairo_push_group(cc);
    /* Start with "over" operator */
    cairo_set_operator(cc, CAIRO_OPERATOR_OVER);

    if(dst != R_NilValue)
    {
        /* Play the destination function to draw the destination */
        cpp11::function{dst}();
    }
    /* Set the group operator */
    cairo_set_operator(cc, CairoOperator(op));
    /* Play the source function to draw the source */
    cpp11::function{src}();

    /* Close group and return the resulting pattern */
    cairo_group = cairo_pop_group(cc);

    return cairo_group;
}

void termgd::Cairo_line_type(const pGEcontext gc)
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

bool termgd::Cairo_begin()
{
    bool grouping = current_group >= 0 && (cairo_get_operator(cc) == CAIRO_OPERATOR_CLEAR ||
                                          cairo_get_operator(cc) == CAIRO_OPERATOR_SOURCE);
    if(current_mask >= 0)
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

void termgd::Cairo_end(bool grouping)
{
    if(grouping)
    {
        cairo_pattern_t* source = cairo_pop_group(cc);
        cairo_set_source(cc, source);
        cairo_paint(cc);
        cairo_pattern_destroy(source);
    }
    if(current_mask >= 0)
    {
        /* If masking, use temporary pattern as source and mask that */
        cairo_pattern_t* source = cairo_pop_group(cc);
        cairo_pattern_t* mask = masks[current_mask];
        cairo_set_source(cc, source);
        cairo_mask(cc, mask);
        /* Release temporary pattern */
        cairo_pattern_destroy(source);
    }
}

void termgd::Cairo_fill(const pGEcontext gc)
{
    /* patternFill overrides fill */
    if(gc->patternFill != R_NilValue)
    {
        SEXP ref = gc->patternFill;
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
    else if(R_ALPHA(gc->fill) > 0)
    {
        cairo_set_antialias(cc, CAIRO_ANTIALIAS_NONE);
        Cairo_color(gc->fill);
        cairo_fill_preserve(cc);
        cairo_set_antialias(cc, antialias);
    }
}

void termgd::Cairo_stroke(const pGEcontext gc)
{
    if(R_ALPHA(gc->col) > 0 && gc->lty != -1)
    {
        Cairo_color(gc->col);
        Cairo_line_type(gc);
        cairo_stroke(cc);
    }
}

void termgd::Cairo_rect(double x0, double y0, double x1, double y1, const pGEcontext gc, int op)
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

    bool grouping = Cairo_begin();
    cairo_new_path(cc);
    cairo_rectangle(cc, x0, y0, x1 - x0, y1 - y0);
    if(op)
    { /* fill */
        Cairo_fill(gc);
    }
    else
    {
        Cairo_stroke(gc);
    }
    Cairo_end(grouping);
}

void termgd::Cairo_circle(double x, double y, double r, const pGEcontext gc, int op)
{
    bool grouping = Cairo_begin();
    cairo_new_path(cc);
    /* move to start of circle arc */
    cairo_new_sub_path(cc);
    /* radius 0.5 seems to be visible */
    cairo_arc(cc, x, y, (r > 0.5 ? r : 0.5), 0.0, 2 * M_PI);
    if(op)
    { /* fill */
        Cairo_fill(gc);
    }
    else
    {
        Cairo_stroke(gc);
    }
    Cairo_end(grouping);
}

void termgd::Cairo_polyline_path(int n, double* x, double* y)
{
    int i;
    cairo_move_to(cc, x[0], y[0]);
    for(i = 0; i < n; i++)
        cairo_line_to(cc, x[i], y[i]);
}

void termgd::Cairo_polygon_path(int n, double* x, double* y)
{
    int i;
    cairo_move_to(cc, x[0], y[0]);
    for(i = 0; i < n; i++)
        cairo_line_to(cc, x[i], y[i]);
    cairo_close_path(cc);
}

void termgd::Cairo_polygon(int n, double* x, double* y, const pGEcontext gc, int op)
{
    bool grouping = Cairo_begin();
    cairo_new_path(cc);
    Cairo_polygon_path(n, x, y);
    if(op)
    { /* fill */
        Cairo_fill(gc);
    }
    else
    {
        Cairo_stroke(gc);
    }
    Cairo_end(grouping);
}

void termgd::Cairo_path_path(double* x, double* y, int npoly, int* nper)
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

void termgd::Cairo_path(double* x, double* y, int npoly, int* nper, Rboolean winding, const pGEcontext gc, int op)
{
    bool grouping = Cairo_begin();
    cairo_new_path(cc);
    Cairo_path_path(x, y, npoly, nper);
    if(op)
    { /* fill */
        if(winding)
            cairo_set_fill_rule(cc, CAIRO_FILL_RULE_WINDING);
        else
            cairo_set_fill_rule(cc, CAIRO_FILL_RULE_EVEN_ODD);
        Cairo_fill(gc);
    }
    else
    {
        Cairo_stroke(gc);
    }
    Cairo_end(grouping);
}

void termgd::Cairo_fill_stroke_path(SEXP path)
{
    /* increment the "appending" count */
    appending++;
    /* clear the current path */
    cairo_new_path(cc);
    /* play the path function to build the path */
    cpp11::function{path}();
    /* decrement the "appending" count */
    appending--;
}

void termgd::Cairo_fill_stroke(SEXP path, int, const pGEcontext gc, int op)
{
    bool grouping = Cairo_begin();
    Cairo_fill_stroke_path(path);
    if(op)
    { /* fill */
        Cairo_fill(gc);
    }
    else
    {
        Cairo_stroke(gc);
    }
    Cairo_end(grouping);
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

/// The returned surface reads from image_data, which must outlive it
cairo_surface_t* createImageSurface(unsigned int* raster, int w, int h, std::vector<unsigned char>& image_data)
{
    int i;
    image_data.resize(4 * static_cast<size_t>(w) * h);
    /* The R ABGR needs to be converted to a Cairo ARGB
     * AND values need to by premultiplied by alpha
     */
    for(i = 0; i < w * h; i++)
    {
        int alpha = R_ALPHA(raster[i]);
        image_data[i * 4 + 3] = (unsigned char) alpha;
        if(alpha < 255)
        {
            image_data[i * 4 + 2] = (unsigned char) (R_RED(raster[i]) * alpha / 255);
            image_data[i * 4 + 1] = (unsigned char) (R_GREEN(raster[i]) * alpha / 255);
            image_data[i * 4 + 0] = (unsigned char) (R_BLUE(raster[i]) * alpha / 255);
        }
        else
        {
            image_data[i * 4 + 2] = R_RED(raster[i]);
            image_data[i * 4 + 1] = R_GREEN(raster[i]);
            image_data[i * 4 + 0] = R_BLUE(raster[i]);
        }
    }
    return cairo_image_surface_create_for_data(image_data.data(), CAIRO_FORMAT_ARGB32, w, h, 4 * w);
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

void PG_text_extents(cairo_t*, PangoLayout* layout, gint* lbearing, gint* rbearing, gint* width, gint* ascent, gint* descent, int ink)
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

void applyFontVar(cairo_t* cc, cairo_font_face_t* cairo_face, SEXP font, int num_var)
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
        for(i = 0; i < num_var; i++)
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
                i = num_var;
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

