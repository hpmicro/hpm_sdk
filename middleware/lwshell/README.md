# LwSHELL (lwshell)

HPMicro middleware component wrapping [MaJerle/lwshell](https://github.com/MaJerle/lwshell),
taken from the upstream **develop** branch (commit `e132c94`), imported verbatim.

## What is in this directory

| Path | Origin |
|---|---|
| `src/lwshell.c` | upstream, unmodified |
| `include/lwshell/lwshell.h` | upstream, unmodified |
| `include/lwshell/lwshell_opt.h` | upstream, unmodified |
| `include/lwshell/lwshell_opts_template.h` | upstream, unmodified |
| `CMakeLists.txt` | added by HPMicro |
| `LICENSE` | upstream, unmodified (MIT) |

## Enabling

The component is gated on `CONFIG_LWSHELL`, so the application must set it before
`find_package(hpm-sdk)`:

```cmake
set(CONFIG_LWSHELL 1)
find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
```

## You must provide `lwshell_opts.h`

`include/lwshell/lwshell_opt.h` unconditionally does `#include "lwshell_opts.h"`, but
upstream ships only `lwshell_opts_template.h`. **Any application using this component
must supply its own `lwshell_opts.h`** on the include path, otherwise the build fails
inside `lwshell_opt.h` with `No such file or directory`.

Copy `include/lwshell/lwshell_opts_template.h` and set the `LWSHELL_CFG_*` macros you
need. See `samples/lwshell/inc/lwshell_opts.h` for a working example.

## `LWSHELL_CFG_MAX_CMD_NAME_LEN` is a no-op

`lwshell_opt.h` offers this macro, but nothing in the library reads it, in v1.2.0 or in
any later upstream revision. Command names are kept as plain `const char *` in
`lwshell_cmd_t::name`, so there is no fixed-size buffer and no length limit to
configure. Setting it changes nothing.

## `__DOXYGEN__`

`lwshell.h` and `lwshell.c` test `__DOXYGEN__` in `#if` expressions to expose members
that exist only for the generated documentation, but never define it. Since the SDK
builds with `-Wundef`, each use site emits a warning unless the application defines the
macro, e.g. in its `lwshell_opts.h`.

## Porting

LwSHELL has no board port layer. It is driven entirely by two calls:

- `lwshell_input(&byte, 1)` — feed one received byte
- `lwshell_set_output_fn(cb)` — register a callback that receives every string the
  library wants to echo (character echo, backspace, prompt-less newline, `listcmd` output)

Note that `LWSHELL_CFG_USE_OUTPUT` must be `1` for the library to echo anything at all.

---

# Upstream

## Lightweight shell

LwSHELL is lightweight, platform independent, command line shell for embedded systems.
It targets communication with embedded systems from remote terminal to quickly send commands and xto retrieve data from the device.

<h3>Read first: <a href="https://docs.majerle.eu/projects/lwshell/">Documentation</a></h3>

## Features

* Lightweight commands shell for embedded systems
* Platform independent and very easy to port
    * Development of library under Win32 platform
* Written in C language (C99)
* No dynamic allocation, maximum number of commands assigned at compile time
* Highly configurable
* Simple help-text with `cmd -h` option
* User friendly MIT license

## Contribute

Fresh contributions are always welcome. Simple instructions to proceed::

1. Fork Github repository
2. Respect [C style & coding rules](https://github.com/MaJerle/c-code-style) used by the library
3. Create a pull request to develop branch with new features or bug fixes

Alternatively you may:

1. Report a bug
2. Ask for a feature request
