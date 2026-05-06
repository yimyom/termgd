termgd <- function(width=640, height=480, pointsize=12, bg="transparent",
                   canvas="white", units="px", dpi="auto", ...)
{
	if(length(units)!=1 || ! units %in% c("px","pt","in","cm","mm"))
		stop("invalid unit (supported are px, pt, in, cm and mm)")

    ## res is used in bitmap wrappers to set dpi
    ## the default is NA so we only honor it if it's set to a non-default value
    res <- list(...)$res

    if(!is.null(res) && all(!is.na(res)))
        dpi <- res

	if(any(dpi=="auto" || dpi==""))
        dpi <- 0

	if(length(dpi)!=1 || !is.numeric(dpi) || dpi<0)
		stop("invalid dpi specification (must be 'auto' or a positive number)")
	dpi <- as.double(dpi)
	## unit multiplier: >0 mpl to get inches, <0 mpl to get device pixels
	umpl <- as.double(c(-1, 1/72, 1, 1/2.54, 1/25.4)[units==c("px","pt","in","cm","mm")])

	gdn <- termgd_create_new_device(width, height, pointsize, bg, canvas, umpl, dpi, ..., PACKAGE='termgd')
	par(bg=bg)
	invisible(structure(gdn,class='termgd'))
}
