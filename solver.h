#ifndef SOLVER_H
#define SOLVER_H

#include "base.h"
#include <vector>

// Giải bằng thuật toán đơn giản (beam search)
std::vector<Enn> solve_simple_beam(const Field& field);

// Giải bằng thuật toán naive (thử tất cả các khả năng)
std::vector<Enn> solve_naive(const Field& field);

// Giải bằng beam search song song với OpenMP (tối ưu hơn)
std::vector<Enn> solve_beam_parallel(const Field& field, size_t beam_width = 1200, size_t max_depth = 70);

// Giải bằng beam search song song với OpenMP - phiên bản 2 (có border bonus)
std::vector<Enn> solve_beam_parallel_v2(const Field& field, size_t beam_width = 1850, size_t max_depth = 90);

// Giải bằng beam search song song với OpenMP - phiên bản 3 (xây từng layer, border bonus chỉ khi cả 2 vị trí sát biên)
std::vector<Enn> solve_beam_parallel_v3(const Field& field, size_t beam_width = 1850, size_t max_depth = 90);

// Giải bằng beam search song song với OpenMP - phiên bản 4 (xây từ ngoài vào trong, ưu tiên góc và biên)
std::vector<Enn> solve_beam_parallel_v4(const Field& field, size_t beam_width = 1850, size_t max_depth = 90);

// Thuật toán rule-based BFS để thu gọn về ma trận center nhỏ hơn
std::vector<Enn> solve_rule_base(Field& field, size_t small_n = 10, bool use_center_solver = false);

// Thuật toán rule-based dùng beam search để xây viền (không khóa vị trí)
std::vector<Enn> solve_rule_base_beam(Field& field, size_t small_n = 10, bool use_center_solver = false);

#endif // SOLVER_H

