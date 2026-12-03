CXX := g++
CXX_FLAGS := -Wall -std=c++20 -march=native -Wextra -pedantic -Werror -O3

.PHONY: test clean

test: main.exe
	 ./main.exe

main.exe: main.cpp
	$(CXX) $(CXX_FLAGS) main.cpp -o main.exe

clean:
	rm -f main.exe
