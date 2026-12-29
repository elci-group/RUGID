CXXFLAGS = -O3 -std=c++17 -Wall -Wextra -Werror -fPIC -fno-exceptions -fno-rtti
all: libboing.a check
libboing.a: boing.o
	$(AR) rcs $@ $<
boing.o: boing.cpp boing.h
	$(CXX) $(CXXFLAGS) -c $<
test: test.cpp libboing.a
	$(CXX) $(CXXFLAGS) $^ -o $@
check: test
	./test
sanitize:
	$(CXX) -O1 -g -std=c++17 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie boing.cpp test.cpp -o checked
	./checked
viewer: libboing.a
	python3 viewer.py
clean:
	rm -f boing.o libboing.a checked test
.PHONY: all check sanitize clean viewer
