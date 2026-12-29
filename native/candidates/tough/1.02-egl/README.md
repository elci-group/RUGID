# RUGID Tough EGL 1.02

Launch RGDT00003. No controller input required. Capture the last notification and the time relative to any crash. The trace is /data/RGDT00003.log if writable. Copy before relaunch. The previous builds used a single message for failures during display lookup, EGL initialisation and ES API binding. 07A, 07B and 07C now distinguish these and sample eglGetError immediately. On device setup failure the app requests a 30-second hold before cleanup. After normal cleanup it logs 24 and requests a brief delay before returning zero. A crash during the hold and one during cleanup have different implications.

Version 1.02 requests 64 MiB system and 128 MiB video shared pools, with 48 MiB mapped flexible limit. This experiment also uses explicit EGL version outputs. No console results are available. The city follows the teal screen when the context succeeds. 22 depth PASS means the independent pixel control succeeded. No Hackney replay in this diagnostic.

Run bash check.sh with g++ and EGL/GLESv2 runtime libraries. The first three host.log failures are deliberate injected tests. The following offscreen run uses Mesa software rendering. Build with OpenOrbis v0.5.4, OPENORBIS_ROOT and OO_PS4_TOOLCHAIN set to the SDK directory, bin/linux on PATH, LLVM 18 CLANGXX and LD_LLD absolute paths and PkgTool.Core dependencies installed. Run bash package.sh new-directory.
