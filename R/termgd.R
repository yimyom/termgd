# termgd: a terminal graphics device for R
# Copyright (C) 2026 David Bellot <david.bellot@gmail.com>
# 
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
# 
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
# 
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

#' Terminal graphic device
#'
#' Initialize a termgd graphics device and try to automatically find
#' the best image protocol used by the terminal unless specified.
#'
#' @param width Initial plot width (pixels).
#' @param height Initial plot height (pixels).
#' @param zoom Initial plot zoom level (For example: 2 corresponds
#'   to 200%, 0.5 would be 50%.).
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
#'
#' @return No return value, called to initialize graphics device.
#'
#' @importFrom unigd ugd
#' @export
#'
#' @examples
#' \dontrun{
#'
#' termgd() # Initialize graphics device
#'
#' # Plot something
#' x <- seq(0, 3 * pi, by = 0.1)
#' plot(x, sin(x), type = 'l')
#'
#' dev.off() # alternatively: termgd_close()
#' }
termgd <- function(
               protocol = c('auto', 'kitty', 'iterm2', 'sixel'),
               width = getOption('termgd.width', 720),
               height = getOption('termgd.height', 576),
               zoom = getOption('termgd.zoom', 1),
               bg = getOption('termgd.bg', 'white'),
               pointsize = getOption('termgd.pointsize', 12),
               system_fonts = getOption('termgd.system_fonts', list()),
               user_fonts = getOption('termgd.user_fonts', list()),
               reset_par = getOption('termgd.reset_par', FALSE),
               verbose = getOption('termgd.verbose', FALSE))
{
    if(missing(protocol))
        protocol = 'auto'

    udev <- unigd::ugd(
          width / zoom,
          height / zoom,
          bg,
          pointsize,
          system_fonts,
          user_fonts,
          reset_par
        )
    icecream::ic(udev)

    attached = termgd__(udev)

    if(attached)
    {
        if(verbose)
        {
            cat(sprintf('termgd graphics device using protocol %s\n', protocol))
            cat(termgd_details_(udev))
        }
    }
    else
    {
        dev.off(udev)
        stop('termgd: failed to start the graphics device')
    }
}

#' Close termgd device.
#'
#' This achieves the same effect as [grDevices::dev.off()],
#' but will only close the device if it has the termgd type.
#'
#' @param which Which device (ID).
#' @param all Should all running termgd devices be closed?
#'
#' @return Number and name of the new active device (after the specified device
#'   has been shut down).
#'
#' @importFrom grDevices dev.cur
#' @importFrom unigd ugd_close
#' @export
#'
#' @examples
#' \dontrun{
#'
#' termgd()
#' hist(rnorm(100))  # draw something
#' termgd_close()
#'
#' termgd()
#' termgd()
#' termgd()
#' termgd_close(all = TRUE)
#' }
termgd_close <- function(which = dev.cur(), all = FALSE)
{
    ugd_close(which, all) # todo: only close httpgd client devices?
}
