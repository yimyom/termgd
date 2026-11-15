#' Open a graphics device displaying plots in the terminal
#'
#' @param width,height Size of the plot in pixels.
#' @param pointsize Default point size of text.
#' @param bg Background colour.
#' @param res Resolution in ppi, used to scale text and line widths.
#' @param antialias Cairo antialiasing method.
#' @param family,symbolfamily Default font family and font family used for symbols.
#' @param protocol Terminal graphics protocol: `"kitty"` (the plot is updated
#'   at every change), or `"iterm2"` / `"sixel"` (the plot is displayed once
#'   the top-level R command that drew it has completed).
#' @export
termgd <- function(width = 640, height = 480, pointsize = 12,
                   bg = "white", res = 72,
                   antialias = c("default", "none", "gray", "subpixel"),
                   family = "sans", symbolfamily = "Symbol",
                   protocol = c("kitty", "iterm2", "sixel"))
{
    if(width<=0)
        stop('Invalid width argument (<= 0)')
    if(height<=0)
        stop('Invalid height argument (<= 0)')
    if(pointsize<=0)
        stop('Invalid pointsize argument (<= 0)')

    antialias <- match.arg(antialias)
    protocol <- match.arg(protocol)
    termgd_open(as.integer(width), as.integer(height), pointsize, bg, as.integer(res),
                 antialias, family, symbolfamily, protocol)
    invisible()
}

#' Display (again) the current plot of the termgd device
#' @export
show_plot <- function()
{
    if(!identical(names(dev.cur()), "termgd"))
        stop("the current device is not a termgd device")
    termgd_show_plot()
    invisible()
}
