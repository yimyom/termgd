#' Open a terminal graphics device
#'
#' Creates a graphics device for terminal rendering

#' @param width Device width in inches
#' @param height Device height in inches
#' @param pointsize Default font size
#' @param protocol the graphic terminal protocol to use. Default is 'kitty'

#' @export
#'
#' @example
#' On a terminal with graphics capabilities (exple: Kitty, Wezterm, Foot, iTerm2, etc...)
#' the following will display the plot directly into the terminal
#' termgd()
#' plot(rnorm(20), t='l', col=2)
#' dev.off()
termgd <- function(width = 640, height = 480, pointsize = 12, protocol=c('kitty','iterm2','sixel') )
{
    invisible(.Call(termgd_create, width, height, pointsize, protocol))
}
