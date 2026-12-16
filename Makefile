CXX := g++
CXXFLAGS := -O3 -march=native -std=c++11

.PHONY: all clean

all: samplecode run target

samplecode: samplecode.cpp ObjectiveFunction.cpp Operation.cpp
	$(CXX) $(CXXFLAGS) -o samplecode samplecode.cpp ObjectiveFunction.cpp Operation.cpp

run: run.cpp
	$(CXX) $(CXXFLAGS) -o run run.cpp

target: target-runner.cpp
	$(CXX) $(CXXFLAGS) -o target-runner target-runner.cpp

clean:
	rm -f samplecode run
