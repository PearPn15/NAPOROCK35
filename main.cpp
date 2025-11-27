#include "base.h"
#include "solver.h"
#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>

// Đọc ma trận từ stdin
Field read_field_from_stdin() {
    size_t size;
    std::cin >> size;
    
    if (size < 4 || size > 24 || size % 2 != 0) {
        std::cerr << "Kích thước không hợp lệ! Phải là số chẵn từ 4 đến 24." << std::endl;
        exit(1);
    }
    
    
    std::vector<std::vector<uint16_t>> data(size);
    
    for (size_t i = 0; i < size; i++) {
        data[i].resize(size);
        std::string line;
        std::getline(std::cin, line);
        if (line.empty()) {
            std::getline(std::cin, line);
        }
        
        std::istringstream iss(line);
        for (size_t j = 0; j < size; j++) {
            if (!(iss >> data[i][j])) {
                std::cerr << "Lỗi đọc dữ liệu ở hàng " << (i + 1) << ", cột " << (j + 1) << std::endl;
                exit(1);
            }
        }
    }
    
    return Field(size, data);
}

Field read_field_simple() {
    size_t size;
    std::cin >> size;
    
    if (size < 4 || size > 24 || size % 2 != 0) {
        std::cerr << "Kích thước không hợp lệ!" << std::endl;
        exit(1);
    }
    
    std::vector<std::vector<uint16_t>> data(size);
    
    for (size_t i = 0; i < size; i++) {
        data[i].resize(size);
        for (size_t j = 0; j < size; j++) {
            std::cin >> data[i][j];
        }
    }
    
    return Field(size, data);
}

void print_help() {
    std::cout << "Sử dụng: solver [OPTIONS]\n\n";
    std::cout << "OPTIONS:\n";
    std::cout << "  --simple              Đọc input đơn giản (chỉ số, không cần format)\n";
    std::cout << "  --parallel            Dùng beam search song song (mặc định)\n";
    std::cout << "  --parallel-v2        Dùng beam search song song v2 (có border bonus)\n";
    std::cout << "  --parallel-v3        Dùng beam search song song v3 (xây từng layer, border bonus khi cả 2 sát biên)\n";
    std::cout << "  --parallel-v4        Dùng beam search song song v4 (xây từ ngoài vào trong, ưu tiên góc và biên)\n";
    std::cout << "  --naive               Dùng thuật toán naive\n";
    std::cout << "  --rule-bfs            Dùng rule-based BFS để xây viền (khóa vị trí)\n";
    std::cout << "  --rule-beam           Dùng rule-based beam search để xây viền (không khóa vị trí)\n";
    std::cout << "  --rule-size=N         Kích thước center sau khi xây viền (mặc định: 10)\n";
    std::cout << "  --help                Hiển thị hướng dẫn này\n\n";
    std::cout << "Ví dụ:\n";
    std::cout << "  solver --rule-beam --parallel-v2 --rule-size=8\n";
    std::cout << "  solver --rule-bfs --parallel\n";
}

int main(int argc, char* argv[]) {
    std::cout << "=== Solver C++ - Giải puzzle xoay ma trận ===" << std::endl;
    std::cout << std::endl;
    
    // Kiểm tra các tham số
    bool use_simple_input = false;
    std::string solver_mode = "parallel";
    bool use_rule_phase = false;
    std::string rule_method = "bfs";  // "bfs" hoặc "beam"
    size_t rule_target_size = 10;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_help();
            return 0;
        } else if (arg == "--simple") {
            use_simple_input = true;
        } else if (arg == "--parallel-v4" || arg == "--parallel4") {
            solver_mode = "parallel_v4";
        } else if (arg == "--parallel-v3" || arg == "--parallel3") {
            solver_mode = "parallel_v3";
        } else if (arg == "--parallel-v2" || arg == "--parallel2") {
            solver_mode = "parallel_v2";
        } else if (arg == "--parallel") {
            solver_mode = "parallel";
        } else if (arg == "--naive") {
            solver_mode = "naive";
        } else if (arg == "--rule-bfs") {
            use_rule_phase = true;
            rule_method = "bfs";
        } else if (arg == "--rule-beam") {
            use_rule_phase = true;
            rule_method = "beam";
        } else if (arg.rfind("--rule-size=", 0) == 0) {
            try {
                size_t parsed = std::stoul(arg.substr(std::string("--rule-size=").size()));
                if (parsed >= 2 && parsed <= 24) {
                    rule_target_size = parsed;
                    use_rule_phase = true;
                } else {
                    std::cerr << "Cảnh báo: --rule-size phải từ 2 đến 24, dùng giá trị mặc định 10" << std::endl;
                }
            } catch (...) {
                std::cerr << "Cảnh báo: Không thể parse --rule-size, dùng giá trị mặc định 10" << std::endl;
            }
        } else {
            std::cerr << "Cảnh báo: Không nhận diện được option '" << arg << "'" << std::endl;
            std::cerr << "Dùng --help để xem hướng dẫn" << std::endl;
        }
    }
    
    Field field;
    
    if (use_simple_input) {
        // Chế độ đơn giản: chỉ đọc số
        field = read_field_simple();
    } else {
        // Chế độ tương tác
        field = read_field_from_stdin();
    }
    
    std::cout << std::endl;
    std::cout << "Ma trận đã nhập:" << std::endl;
    for (size_t i = 0; i < field.size(); i++) {
        for (size_t j = 0; j < field.size(); j++) {
            std::cout << field(j, i).id << " ";
        }
        std::cout << std::endl;
    }
    std::cout << std::endl;
    
    std::cout << "Số cặp hiện tại: " << field.pairs() << std::endl;
    std::cout << "Số cặp tối đa: " << (field.size() * field.size() / 2) << std::endl;
    std::cout << std::endl;
    
    std::cout << "Đang giải..." << std::endl;
    
    Field working_field = field.clone();
    std::vector<Enn> prefix_rule_ops;
    
    if (use_rule_phase) {
        size_t target = std::min(rule_target_size, working_field.size());
        if (target < 2) {
            target = 2;
        }
        
        if (rule_method == "beam") {
            std::cout << "Chạy rule-based beam search để xây viền (không khóa vị trí)..." << std::endl;
            std::cout << "Mục tiêu: thu gọn về " << target << "x" << target << " center" << std::endl;
            prefix_rule_ops = solve_rule_base_beam(working_field, target);
            std::cout << "Rule-based beam search hoàn thành với " << prefix_rule_ops.size() << " thao tác." << std::endl;
        } else {
            std::cout << "Chạy rule-based BFS để xây viền (khóa vị trí)..." << std::endl;
            std::cout << "Mục tiêu: thu gọn về " << target << "x" << target << " center" << std::endl;
            prefix_rule_ops = solve_rule_base(working_field, target);
            std::cout << "Rule-based BFS hoàn thành với " << prefix_rule_ops.size() << " thao tác." << std::endl;
        }
        
        std::cout << "Số cặp sau rule-based phase: " << working_field.pairs() << std::endl;
        std::cout << std::endl;
    }
    
    const Field& solver_field = working_field;
    
    std::vector<Enn> solver_ops;
    if (solver_mode == "parallel_v4") {
        std::cout << "Sử dụng beam search song song v4 (xây từ ngoài vào trong, ưu tiên góc và biên)..." << std::endl;
        solver_ops = solve_beam_parallel_v4(solver_field, 1850, 90);
    } else if (solver_mode == "parallel_v3") {
        std::cout << "Sử dụng beam search song song v3 (xây từng layer, border bonus khi cả 2 sát biên)..." << std::endl;
        solver_ops = solve_beam_parallel_v3(solver_field, 8850, 500);
    } else if (solver_mode == "parallel_v2") {
        std::cout << "Sử dụng beam search song song v2 (OpenMP với border bonus)..." << std::endl;
        solver_ops = solve_beam_parallel_v2(solver_field, 1250, 200);
    } else if (solver_mode == "parallel") {
        std::cout << "Sử dụng beam search song song (OpenMP)..." << std::endl;
        solver_ops = solve_beam_parallel(solver_field, 1500, 300);
    } else if (solver_mode == "naive") {
        std::cout << "Sử dụng thuật toán naive..." << std::endl;
        solver_ops = solve_naive(solver_field);
    } else {
        std::cout << "Sử dụng beam search đơn giản..." << std::endl;
        std::cout << "(Gợi ý: Dùng --parallel để dùng beam search song song, --parallel-v2 để dùng v2)" << std::endl;
        solver_ops = solve_simple_beam(solver_field);
    }
    
    std::vector<Enn> solution;
    solution.reserve(prefix_rule_ops.size() + solver_ops.size());
    solution.insert(solution.end(), prefix_rule_ops.begin(), prefix_rule_ops.end());
    solution.insert(solution.end(), solver_ops.begin(), solver_ops.end());
    
    std::cout << std::endl;
    std::cout << "=== KẾT QUẢ ===" << std::endl;
    std::cout << "Tổng số thao tác: " << solution.size() << std::endl;
    if (use_rule_phase) {
        std::cout << "  - Rule-based phase: " << prefix_rule_ops.size() << " thao tác" << std::endl;
        std::cout << "  - Solver phase: " << solver_ops.size() << " thao tác" << std::endl;
    }
    std::cout << std::endl;
    
    // Kiểm tra kết quả
    Field test_field = field.clone();
    for (const Enn& enn : solution) {
        test_field.guide(enn);
    }
    
    size_t final_pairs = test_field.pairs();
    size_t max_pairs = field.size() * field.size() / 2;
    std::cout << "Số cặp sau khi giải: " << final_pairs << " / " << max_pairs;
    if (final_pairs == max_pairs) {
        std::cout << " ✅ HOÀN THÀNH!" << std::endl;
    } else {
        std::cout << " ⚠️ Chưa hoàn thành" << std::endl;
    }
    std::cout << std::endl;
    
    // In các thao tác (có thể comment nếu output quá dài)
    if (solution.size() <= 100) {
        std::cout << "Các thao tác (x, y, n):" << std::endl;
        for (size_t i = 0; i < solution.size(); i++) {
            const Enn& enn = solution[i];
            std::cout << "  " << (i + 1) << ": (" 
                      << enn.x() << ", " << enn.y() << ", " << enn.n() << ")" << std::endl;
        }
        std::cout << std::endl;
    } else {
        std::cout << "(Bỏ qua in chi tiết " << solution.size() << " thao tác vì quá dài)" << std::endl;
        std::cout << std::endl;
    }
    
    // In ma trận kết quả (có thể comment nếu quá lớn)
    if (test_field.size() <= 12) {
        std::cout << "Ma trận sau khi giải:" << std::endl;
        for (size_t i = 0; i < test_field.size(); i++) {
            for (size_t j = 0; j < test_field.size(); j++) {
                std::cout << std::setw(3) << test_field(j, i).id << " ";
            }
            std::cout << std::endl;
        }
    }
    
    return (final_pairs == max_pairs) ? 0 : 1;
}

