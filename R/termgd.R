#' Open a graphics device that displays plots in the terminal
#'
#' `termgd()` opens a graphics device whose output is rendered
#' directly in the terminal. The device behaves like any other
#' R graphics device: `plot()`, `par()`, `dev.off()`, etc. all
#' work as usual.
#'
#' @details
#' The three protocols differ in capability and update semantics:
#'
#' \describe{
#'   \item{`"kitty"`}{The Kitty graphics protocol, supported by kitty, WezTerm,
#'     Ghostty and others.}
#'   \item{`"iterm2"`}{The iTerm2 inline image protocol, supported by iTerm2,
#'     WezTerm and others.}
#'   \item{`"sixel"`}{DEC Sixel graphics, supported by xterm (with
#'     \samp{-ti vt340}), foot, mlterm and many others. The oldest graphics
#'     protocol. Not the most efficient but it is supported by
#'     practically all the terminal.}
#' }
#'
#' The chosen protocol must be supported by the terminal in which R is
#' running. If it is not, either plots will not appear (the device still opens and
#' drawing calls succeed, but nothing is visible) or strange characters will be
#' displayed in the terminal. In this case, just clear the screen and change the
#' protocol.
#'
#' Tmux is supported out of the box. Nothing special to do.
#'
#' @param width,height Width and height of the plot surface in pixels. Both
#'   must be positive. Defaults are `800` and `600`. The terminal must have
#'   room for the image; the rendered image is placed at the cursor position
#'   using the protocol's native mechanism, so a large `width`/`height` on a
#'   small terminal will be clipped or scaled by the terminal emulator.
#' @param pointsize Default size of text, in points. Must be positive.
#'   Defaults to `12`. This is the `ps` value used when no explicit `ps` is
#'   given; individual plotting calls may override it with `par(ps = …)`.
#' @param bg Background colour of the plot surface, as any valid R colour
#'   specification (see [grDevices::col2rgb()]). Defaults to `"white"`. The
#'   background is painted when a new page begins, including the initial page
#'   opened by the device.
#' @param res Resolution in pixels per inch (PPI). Used to scale text and line
#'   widths so that a given point size corresponds to the intended physical
#'   size. Defaults to `72`. For typical screen use, `96` or `120` often gives
#'   more natural text sizes relative to the plot dimensions; this is a matter
#'   of taste. `res` does **not** change the plot dimensions in pixels.
#' @param antialias Cairo antialiasing mode. One of `"default"`, `"none"`,
#'   `"gray"` or `"subpixel"`. The default is usually correct; `"none"` can be
#'   useful for very small plots or when a sharp, aliased look is desired.
#' @param family Default font family. Any family known to fontconfig — for
#'   example `"sans"`, `"serif"`, `"mono"`, or a specific family such as
#'   `"DejaVu Sans"`. Defaults to `"sans"`. This is only the default family;
#'   individual plots may override it with `par(family = …)`.
#' @param symbolfamily Font family used for plotmath symbols (e.g. Greek
#'   letters and mathematical symbols). Defaults to `"Symbol"`. Rarely needs to
#'   be changed; it may need to be set to a font that actually contains the
#'   glyphs you use.
#' @param protocol Terminal graphics protocol to use. One of `"kitty"`,
#'   `"iterm2"` or `"sixel"`; see **Details**. The default is `"kitty"`.
#'
#' @return `termgd()` is called for its side effect of opening a new graphics
#'   device and making it the current device (see [grDevices::dev.cur()]). It
#'   returns `invisible()`.
#'
#' @seealso
#' [show_plot()] to re-display the current plot;
#'
#' @examples
#' \dontrun{
#' # Kitty protocol (default)
#' termgd()
#' plot(1:10, main = "Hello, terminal")
#'
#' # Re-display the plot (e.g. after clearing the terminal)
#' show_plot()
#'
#' # Switch to iTerm2 protocol
#' dev.off()
#' termgd(protocol = "iterm2")
#' hist(rnorm(1000))
#'
#' dev.off()
#'
#' # Sixel on xterm -ti vt340 or foot
#' termgd(protocol = "sixel", width = 640, height = 480)
#' plot(pressure)
#' dev.off()
#' }
#'
#' @importFrom grDevices dev.cur
#' @export
termgd <- function(width = 800, height = 600, pointsize = 12,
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

#' Display the current plot
#'
#' This function redraws the current plot at the cursor position.
#' This is useful after the terminal has been cleared or resized,
#' or when the previous image has scrolled out of view.
#'
#' The function operates on the **current** device. If the current device is
#' not a `termgd` device, an error is raised. Use [grDevices::dev.set()] to
#' make a `termgd` device current first.
#'
#' @return `show_plot()` is called for its side effect of transmitting the
#'   image to the terminal and returns `invisible()`.
#'
#' @seealso [termgd()] to open a `termgd` device; [grDevices::dev.cur()] to
#'   query the current device; [grDevices::dev.set()] to switch devices.
#'
#' @examples
#' \dontrun{
#' termgd()
#' plot(1:10)
#' show_plot()   # re-post the current plot
#' dev.off()
#' }
#'
#' @importFrom grDevices dev.cur
#' @export
show_plot <- function()
{
    if(!identical(names(grDevices::dev.cur()), "termgd"))
        stop("the current device is not a termgd device")
    termgd_show_plot()
    invisible()
}
