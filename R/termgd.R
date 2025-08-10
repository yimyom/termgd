
#' Terminal graphics device
#'
#' Start a graphics device to display graphs and plots directly in a terminal
#' with support for inline graphics. Several protocols are supported: kitty,
#' iTerm2 and sixel.
#'
#' @param width Plot width (pixels).
#' @param height Plot height (pixels).
#' @param zoom Initial plot zoom level (For example: 2 corresponds to 200%, 0.5 would be 50%.).
#' @param bg Background color.
#' @param pointsize Graphics device point size.
#' @param system_fonts Named list of font names to be aliased with
#'   fonts installed on your system. If unspecified, the R default
#'   families `sans`, `serif`, `mono` and `symbol`
#'   are aliased to the family returned by
#'   `systemfonts::font_info()`.
#' @param user_fonts Named list of fonts to be aliased with font files
#'   provided by the user rather than fonts properly installed on the
#'   system. The aliases can be fonts from the fontquiver package,
#'   strings containing a path to a font file, or a list containing
#'   `name` and `file` elements with `name` indicating
#'   the font alias in the SVG output and `file` the path to a
#'   font file.
#' @param silent When set to `FALSE` no information will be printed to console.
#' @param reset_par If set to `TRUE`, global graphics parameters will be saved
#'   on device start and reset every time the plots are cleared (see
#'   [graphics::par()]).
#' @param protocol select which protocol to use. By default 'auto' will try
#'   to detect which protocols the terminal supports and choose the best. Else
#'   the options are 'auto', 'kitty', 'iterm2', 'sixel'
#'
#' @return No return value, called to initialize graphics device.
#'
#' @importFrom unigd ugd
#' @export
#'
#' @examples
#' \dontrun{
#'
#' termgd() # Initialize the graphics device
#'
#' # Plot something
#' x <- seq(0, 3 * pi, by = 0.1)
#' plot(x, sin(x), type = "l")
#'
#' dev.off() # alternatively: termgd_close()
#' }
termgd <- function(
           width = getOption('termgd.width', 720),
           height = getOption('termgd.height', 576),
           zoom = getOption('termgd.zoom', 1),
           bg = getOption('termgd.bg', 'white'),
           pointsize = getOption('termgd.pointsize', 12),
           system_fonts = getOption('termgd.system_fonts', list()),
           user_fonts = getOption('termgd.user_fonts', list()),
           reset_par = getOption('termgd.reset_par', FALSE),
           silent = getOption('termgd.silent', FALSE),
           protocol = 'auto')
{
    # check the parameters are valid
    stopifnot(zoom > 0,
              pointsize > 0)
    print(protocol)
    protocol <- match.arg(protocol, choices=c('auto','kitty','iterm2','sixel'))

    # build unigd graphics device
    udev = ugd(width/zoom, height/zoom, bg, pointsize, system_fonts,
               user_fonts, reset_par)

    # attach termgd logic to unigd callbacks
    attached = termgd_attach(udev, protocol, silent)
    cat('attached=', attached, '\n')

    if(attached && !silent)
    {
        cat('Termgd: a graphics device for terminal with support for graphics and images\n')
    }
    else
    {
        dev.off(which = udev)
        stop('Failed to start the graphics device')
    }
}

#' Close a termgd device
#'
#' This achieves the same effect as [grDevices::dev.off()],
#' but will only close the device if it has the termgd type.
#'
#' @param which Which device (ID).
#' @param all Should all running termgd devices be closed.
#'
#' @return Number and name of the new active device (after the specified device has been shut down).
#'
#' @importFrom grDevices dev.cur
#' @importFrom unigd ugd_close
#' @export
#'
#' @examples
#' \dontrun{
#'
#' termgd()
#' hist(rnorm(100))
#' termgd_close() # Equvalent to dev.off()
#'
#' termgd()
#' termgd()
#' termgd()
#' termgd_close(all = TRUE)
#' }
termgd_close <- function(which = dev.cur(), all = FALSE)
{
    ugd_close(which, all) # todo: only close termgd client devices?
}
