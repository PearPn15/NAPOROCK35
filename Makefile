CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
# Thêm OpenMP nếu có
OPENMP_FLAGS = $(shell echo $$(if command -v omp_get_max_threads >/dev/null 2>&1 || [ -f /usr/include/omp.h ]; then echo "-fopenmp"; fi))
CXXFLAGS += $(OPENMP_FLAGS)
LDFLAGS = $(OPENMP_FLAGS)
TARGET = solver
SOURCES = main.cpp solver.cpp
OBJECTS = $(SOURCES:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $(TARGET) $(OBJECTS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)

.PHONY: all clean

