set -eu
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined,bounds game.cpp -o host
./host
gcc -std=gnu11 -ffunction-sections -fdata-sections -Wl,--gc-sections -Iopengnm/include -Iopengnm/src gpu.c opengnm/src/{commandbuffer,drawcommandbuffer,error}.c -lm -o check
./check
