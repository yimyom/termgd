#' termgd: Terminal graphics device
#'
#' Terminal Graphics Device
#'
#' @name termgd-package
#' @keywords internal
#' @useDynLib termgd
#'
"_PACKAGE"

#' @importFrom glue glue
.onLoad <- function(libname, pkgname)
{
    version <- utils::packageVersion(pkgname) 
    packageStartupMessage(glue::glue('{pkgname}: a Terminal Graphics Device v{version}'))
}

#' @importFrom grDevices dev.list dev.off
.onUnload <- function(libpath)
{
    libray.dynam.unload('termgd', libpath)
}
#### useDynLib termgd, .registration=TRUE
