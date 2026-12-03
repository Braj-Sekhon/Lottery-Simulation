CXX := g++
CXX_FLAGS := -Wall -Wextra -pedantic -Werror -O3

.PHONY: test clean

test: main.exe
	$$(which time) ./main.exe

main.exe: main.cpp
	$(CXX) $(CXX_FLAGS) main.cpp -o main.exe

clean:
	rm -f main.exe
