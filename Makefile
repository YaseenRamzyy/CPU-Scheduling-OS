CXX = g++
CXXFLAGS = -O2 -Wall -std=c++11

lab6: lab6.cpp
	$(CXX) $(CXXFLAGS) -o lab6 lab6.cpp

clean:
	rm -f lab6
