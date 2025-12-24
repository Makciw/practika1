CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -I./include -I"C:\Users\makst\vcpkg\installed\x64-windows\include"
LDFLAGS = -L"C:\Users\makst\vcpkg\installed\x64-windows\lib" -lstdc++fs
TARGET = database_app

SRCS = src/StringVector.cpp src/Database.cpp src/Query.cpp src/main.cpp
OBJS = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean run