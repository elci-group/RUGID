set -eu
q=review/experiments/teef-qualification
g++ -std=c++17 -Wall -Wextra -Werror -O2 -I$q/host-abi $q/console/device.cpp -l:libEGL.so.1 -l:libGLESv2.so.2 -o simulate
export EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=4
./simulate
