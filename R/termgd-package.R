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

#' termgd: Terminal graphics device for terminals supporting real graphics
#'
#' Terminal graphics device for kitty, sixel, iterm2 and tmux protocols
#'
#' @name termgd-package
#' @useDynLib termgd, .registration=TRUE
'_PACKAGE'

.onLoad <- function(libname, pkgname)
{
}

#' @importFrom grDevices dev.list dev.off
.onUnload <- function(libpath)
{
    termgd_close(all = TRUE)
  library.dynam.unload('termgd', libpath)
}
