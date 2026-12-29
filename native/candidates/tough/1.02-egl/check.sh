set -eu
g++ -Wall -Wextra -Werror -std=c++17 -Ihost-abi faults.cpp -o faults
./faults
g++ -Wall -Wextra -Werror -std=c++17 -Ihost-abi -O2 device.cpp -l:libEGL.so.1 -l:libGLESv2.so.2 -o host
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./host
