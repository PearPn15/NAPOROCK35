# Solver C++ - Nhập ma trận trực tiếp

Chương trình giải puzzle được chuyển đổi từ Rust sang C++ với khả năng nhập ma trận trực tiếp.

## Cách biên dịch

### Trên Linux/Mac:
```bash
cd solver-cpp
make
```

### Trên Windows (với MinGW hoặc MSVC):
```bash
# Với MinGW
g++ -std=c++17 -Wall -Wextra -O2 -o solver.exe main.cpp solver.cpp

# Với MSVC
cl /EHsc /std:c++17 /O2 main.cpp solver.cpp
```

## Cách sử dụng

### Chế độ tương tác:
```bash
./solver
```

Chương trình sẽ yêu cầu:
1. Nhập kích thước ma trận (4-24, phải là số chẵn)
2. Nhập ma trận từng hàng

### Chế độ đơn giản (từ file):
```bash
./solver --simple < input.txt
```

Format file `input.txt`:
```
4
6 3 4 0
1 5 3 5
2 7 0 6
1 2 7 4
```

Dòng đầu là kích thước, các dòng sau là ma trận.

## Ví dụ

Ví dụ ma trận 4x4 (file `example_input.txt`):
```
4
6 3 4 0
1 5 3 5
2 7 0 6
1 2 7 4
```

Chạy với file input:
```bash
./solver --simple < example_input.txt
```

Chương trình sẽ tìm các thao tác xoay (x, y, n) để ghép tất cả các cặp entity.

## Build với CMake

```bash
mkdir build
cd build
cmake ..
make
```

Trên Windows với Visual Studio:
```bash
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022"
cmake --build . --config Release
```

## Cấu trúc

- `base.h`: Định nghĩa các cấu trúc dữ liệu cơ bản (Entity, Enn, Field)
- `solver.h/cpp`: Các thuật toán giải
- `main.cpp`: Chương trình chính với chức năng nhập ma trận

