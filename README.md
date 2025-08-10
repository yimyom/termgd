# `termgd` <img src="man/figures/termgd_logo.svg" align="right" width="25%"/>

<!-- badges: start -->
<!--
[![R-CMD-check](https://github.com/yimyom/termgd/actions/workflows/R-CMD-check.yaml/badge.svg)](https://github.com/yimyom/termgd/actions/workflows/R-CMD-check.yaml)
[![CRAN](https://www.r-pkg.org/badges/version/termgd)](https://CRAN.R-project.org/package=termgd)
![downloads](https://cranlogs.r-pkg.org/badges/grand-total/termgd)
[![Codecov test coverage](https://codecov.io/gh/yimyom/termgd/branch/master/graph/badge.svg)](https://app.codecov.io/gh/yimyom/termgd?branch=master)
-->
<!-- badges: end -->

A graphics device for R that displays on terminal emulator supporting a graphics protocol.
This package was created to allow plotting R graphics even through an SSH connection whenever
the terminal emulator supports one of the following graphics protocol: kitty, iTerm2 or sixel.

While the kitty protocol is the most efficient and advanced, even sixel graphics can be used on
the venerable xterm terminal emulator.

The package has many options to display inline or in a fixed zone of the terminal emulator (if
supported).

## Features

<!--
* Fast plotting
* Interactive plot viewer (client)
* Supports multiple clients concurrently
* Plot resizing and history
* Export various image formats (SVG, PNG, PDF, EPS, ...)
* Powered by [`unigd`](https://github.com/yimyom/unigd)
-->

## Demo

<!--
![](https://user-images.githubusercontent.com/33600480/113182768-92eeda80-9253-11eb-9505-79de107024f7.gif)
-->

## Installation

Install `termgd` from CRAN:

```R
install.packages("termgd")
```

Or get the latest development version from GitHub:

```R
remotes::install_github("yimyom/termgd")
```

See [system requirements](https://yimyom.github.io/termgd/articles/installation.html#system-requirements) for troubleshooting.


### Documentation

<!--
- For users:
  - [How to get started](https://yimyom.github.io/termgd/articles/a01_how-to-get-started.html)
  - [Plotting in `unigd`](https://yimyom.github.io/unigd/articles/b00_guide.html)
  - [Function reference](https://yimyom.github.io/termgd/reference/index.html)
-->
  <!-- - [Benchmarks](https://yimyom.github.io/termgd/articles/c02_benchmarks.html) -->
<!--
  - IDEs &amp; evironments:
    - [VS Code](https://yimyom.github.io/termgd/articles/b01_vscode.html)
    - [RStudio](https://yimyom.github.io/termgd/articles/b02_rstudio.html)
    - [Docker](https://yimyom.github.io/termgd/articles/b03_docker.html)
- For package developers:
  - [termgd API](https://yimyom.github.io/termgd/articles/c01_termgd-api.html)
  <!-- - [Technical documentation](https://yimyom.github.io/termgd/articles/c03_technical-docs.html)
-->

## Contributions welcome!

The various components of `termgd` are written in C++ and R. We welcome contributions of any kind.

## About &amp; License

Depends on `cpp11`.

This project is licensed GPL v3.0.

Full copies of the license agreements used by these components are included in [`./inst/licenses`](https://github.com/yimyom/termgd/tree/master/inst/licenses).
