# RUGID Tough Boot 1.01

Standalone RGDT00002 diagnostic. The original RGDT00001 log and Teef titles remain separate. The first log entry goes to /data/RGDT00002.log at main entry if writable. Copy the log before restarting as each launch truncates it. No controller input needed. Notifications can be hidden by console settings.

Expect 02 startup, 13 teal screen, 20 city running and 22 depth PASS, then automatic exit. Confirm visually that the city moves. A missing notification alone cannot localise a fault. The log marks module loading, EGL, first swap, shader setup, first indexed draw, timed loop, pixel readback and shutdown. The last recorded stage narrows the search. No frame upload, GLSL compiler query or Hackney asset is required. The hardware target uses the built-in texture shader pair. The Linux test uses a GLSL approximation.

Use OpenOrbis 0.5.4 with OPENORBIS_ROOT and OO_PS4_TOOLCHAIN set to the SDK directory and its bin/linux on PATH. Export CLANGXX and LD_LLD as absolute LLVM 18 tool paths. Provide PkgTool.Core runtime dependencies. From this folder run bash package.sh fresh-directory. For Linux use the following commands.

    g++ -std=c++17 -O2 -Wall -Wextra -Werror -Ihost-abi device.cpp -l:libEGL.so.1 -l:libGLESv2.so.2 -o host
    EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./host

48 host frames, 600 console frames. No console test has been performed by the builder. This release tests startup changes derived from Teef E20 Workshop. The original crash cause is unconfirmed.
