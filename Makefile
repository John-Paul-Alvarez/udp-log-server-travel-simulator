CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra
LDLIBS = -pthread

all: logserver travel

logserver: LogServer.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)

travel: Automobile.cpp TravelSimulator.cpp Logger.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)

clean:
	rm -f logserver travel logFile

.PHONY: all clean
