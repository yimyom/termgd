#' @name termgd-package
#' @useDynLib termgd, .registration=TRUE
"_PACKAGE"

#.onLoad <- function(libname, pkgname)
#{
#    cat('onload termgd: an R graphics device for modern R terminals with support for graphics and images\n')
#}

#' @importFrom grDevices dev.list dev.off
.onUnload <- function (libpath)
{
  termgd_close(all = TRUE)
  library.dynam.unload("termgd", libpath)
}
