#include "solver.h"
#include <queue>
#include <unordered_set>
#include <algorithm>
#include <limits>
#include <iostream>
#include <functional>
#include <chrono>
#include <random>
#include <iomanip>
#include <cmath>
#include <map>
#include <tuple>
#include <array>
#include <deque>
#include <set>
#ifdef _OPENMP
#include <omp.h>
#endif

// Cấu trúc để lưu trữ trạng thái trong beam search
struct State {
    Field field;
    std::vector<Enn> ops;
    uint64_t hash;
    size_t penalty;
    
    State(const Field& f, const std::vector<Enn>& o) 
        : field(f.clone()), ops(o), hash(f.get_hash()), penalty(0) {}
    
    // So sánh cho priority_queue (min heap)
    friend bool operator>(const State& a, const State& b) {
        return a.penalty > b.penalty;
    }
};

// Tính penalty cho một field
size_t calculate_penalty(const Field& field) {
    size_t n = field.size();
    size_t r = 0;
    std::vector<std::pair<uint8_t, uint8_t>> posq(n * n, {24, 24});
    size_t fm = 0;
    
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            Entity e = field(j, i);
            auto& pos = posq[e.id];
            if (pos.first == 24) {
                pos = {static_cast<uint8_t>(i), static_cast<uint8_t>(j)};
            } else {
                size_t d = (i > pos.first ? i - pos.first : pos.first - i) + 
                          (j > pos.second ? j - pos.second : pos.second - j);
                if (d > 1) {
                    r += 1ULL << 45;
                    if (d % 2 == 1) {
                        r -= 1;
                    }
                }
                if (d > fm) fm = d;
            }
        }
    }
    
    for (size_t i = 1; i < n; i++) {
        for (size_t j = 1; j < n; j++) {
            bool cond1 = (field(j - 1, i - 1) != field(j, i - 1) || 
                         field(j - 1, i) != field(j, i));
            bool cond2 = (field(j - 1, i - 1) != field(j - 1, i) || 
                         field(j, i - 1) != field(j, i));
            if (cond1 && cond2) {
                r += 1ULL << 30;
            }
        }
    }
    
    return r + (fm << 15);
}

std::vector<Enn> solve_simple_beam(const Field& field) {
    const size_t BEAM_WIDTH = 1000;
    const std::chrono::seconds TIME_LIMIT(120); // Giới hạn 2 phút (120 giây)
    size_t size = field.size();
    size_t max_score = size * size / 2;
    
    auto start_time = std::chrono::steady_clock::now();
    
    std::priority_queue<State, std::vector<State>, std::greater<State>> beam;
    beam.push(State(field, {}));
    
    std::unordered_set<uint64_t> visited;
    
    State best_state = State(field, {});
    best_state.penalty = calculate_penalty(field);
    
    size_t turns = 0;
    while (!beam.empty()) {
        // Kiểm tra thời gian
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
        if (elapsed >= TIME_LIMIT) {
            std::cout << "Đã hết thời gian 2 phút! Trả về kết quả tốt nhất hiện tại." << std::endl;
            return best_state.ops;
        }
        std::vector<State> candidates;
        std::unordered_set<uint64_t> next_visited;
        
        while (!beam.empty() && candidates.size() < BEAM_WIDTH * 10) {
            State current = beam.top();
            beam.pop();
            
            if (current.field.pairs() >= max_score) {
                return current.ops;
            }
            
            // Thử tất cả các thao tác có thể
            for (size_t n = 2; n < size; n++) {
                for (size_t x = 0; x <= size - n; x++) {
                    for (size_t y = 0; y <= size - n; y++) {
                        Field new_field = current.field.clone();
                        Enn enn = Enn::new_enn(x, y, n);
                        new_field.guide(enn);
                        
                        uint64_t hash = new_field.get_hash();
                        if (visited.find(hash) != visited.end() || 
                            next_visited.find(hash) != next_visited.end()) {
                            continue;
                        }
                        next_visited.insert(hash);
                        
                        std::vector<Enn> new_ops = current.ops;
                        new_ops.push_back(enn);
                        
                        State new_state(new_field, new_ops);
                        new_state.penalty = calculate_penalty(new_field);
                        candidates.push_back(new_state);
                    }
                }
            }
        }
        
        // Sắp xếp và chọn BEAM_WIDTH tốt nhất
        std::sort(candidates.begin(), candidates.end(), 
                  [](const State& a, const State& b) {
                      return a.penalty < b.penalty;
                  });
        
        visited.clear();
        while (!beam.empty()) beam.pop();
        
        for (size_t i = 0; i < candidates.size() && i < BEAM_WIDTH; i++) {
            visited.insert(candidates[i].hash);
            beam.push(candidates[i]);
            
            // Cập nhật best_state nếu tìm thấy trạng thái tốt hơn
            if (candidates[i].field.pairs() > best_state.field.pairs() ||
                (candidates[i].field.pairs() == best_state.field.pairs() && 
                 candidates[i].penalty < best_state.penalty)) {
                best_state = candidates[i];
            }
        }
        
        turns++;
        if (turns % 10 == 0) {
            std::cout << "Turn " << turns << ", beam size: " << beam.size() 
                      << ", best pairs: " << (beam.empty() ? 0 : beam.top().field.pairs()) << std::endl;
        }
    }
    
    // Nếu không tìm thấy giải pháp hoàn chỉnh, trả về kết quả tốt nhất
    if (best_state.ops.size() > 0) {
        std::cout << "Không tìm thấy giải pháp hoàn chỉnh. Trả về kết quả tốt nhất với " 
                  << best_state.field.pairs() << " cặp." << std::endl;
        return best_state.ops;
    }
    
    return {};
}

std::vector<Enn> solve_naive(const Field& field) {
    // Thuật toán naive đơn giản: thử tất cả các thao tác theo thứ tự
    const std::chrono::seconds TIME_LIMIT(120); // Giới hạn 2 phút (120 giây)
    auto start_time = std::chrono::steady_clock::now();
    
    size_t size = field.size();
    std::vector<Enn> result;
    Field current = field.clone();
    
    // Tìm và ghép các cặp
    for (size_t i = 0; i < size; i++) {
        // Kiểm tra thời gian
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
        if (elapsed >= TIME_LIMIT) {
            std::cout << "Đã hết thời gian 2 phút! Trả về kết quả hiện tại." << std::endl;
            return result;
        }
        
        for (size_t j = 0; j < size - 1; j++) {
            if (current(j, i) == current(j + 1, i)) {
                continue; // Đã ghép
            }
            
            // Tìm cặp của current(j, i)
            Entity target = current(j, i);
            bool found = false;
            
            for (size_t y = 0; y < size && !found; y++) {
                for (size_t x = 0; x < size && !found; x++) {
                    if ((x != j || y != i) && current(x, y) == target) {
                        // Tìm cách di chuyển để ghép
                        // Đơn giản: thử xoay các ô xung quanh
                        if (x > j && y == i) {
                            // Cần di chuyển sang trái
                            for (size_t n = 2; n <= size && !found; n++) {
                                if (x + 1 >= n && j + n <= size) {
                                    Enn enn = Enn::new_enn(j, i, n);
                                    Field test = current.clone();
                                    test.guide(enn);
                                    if (test(j + 1, i) == target) {
                                        current.guide(enn);
                                        result.push_back(enn);
                                        found = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    return result;
}

// Tính điểm mềm (soft score) cho field - phiên bản tối ưu
// Chỉ tính điểm cho cặp kề và cặp gần (không duyệt toàn bộ lân cận)
size_t soft_score(const Field& field) {
    size_t n = field.size();
    size_t score = 0;
    
    // Điểm cho cặp kề nhau (10 điểm mỗi cặp - đã được tính trong pairs())
    size_t pairs = field.pairs();
    score = pairs * 10;
    
    // Thêm điểm cho các cặp gần (cách 1 ô) - chỉ kiểm tra 4 hướng
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            Entity e = field(j, i);
            
            // Kiểm tra 4 hướng chéo (cách 1 ô)
            if (i > 0 && j > 0 && field(j - 1, i - 1) == e) score += 2;
            if (i > 0 && j + 1 < n && field(j + 1, i - 1) == e) score += 2;
            if (i + 1 < n && j > 0 && field(j - 1, i + 1) == e) score += 2;
            if (i + 1 < n && j + 1 < n && field(j + 1, i + 1) == e) score += 2;
            
            // Kiểm tra cách 2 ô (chỉ 4 hướng chính)
            if (i > 1 && field(j, i - 2) == e) score += 1;
            if (i + 2 < n && field(j, i + 2) == e) score += 1;
            if (j > 1 && field(j - 2, i) == e) score += 1;
            if (j + 2 < n && field(j + 2, i) == e) score += 1;
        }
    }
    
    return score;
}

// Sinh tất cả các thao tác có thể (giống solve_simple_beam: n < size)
std::vector<Enn> generate_all_moves(size_t size) {
    std::vector<Enn> moves;
    // Ước tính số lượng moves: sum(k=2 to size-1) of (size-k+1)^2
    moves.reserve(size * size * size / 3);
    
    // Chỉ thử n từ 2 đến size-1 (giống solve_simple_beam)
    for (size_t k = 2; k < size; k++) {
        for (size_t i = 0; i + k <= size; i++) {
            for (size_t j = 0; j + k <= size; j++) {
                moves.push_back(Enn::new_enn(j, i, k));
            }
        }
    }
    
    return moves;
}

// Cấu trúc Node cho beam search song song
struct BeamNode {
    size_t true_pairs;
    size_t soft_score;
    uint64_t hash;
    Field field;
    std::vector<Enn> path;
    
    bool operator<(const BeamNode& other) const {
        if (true_pairs != other.true_pairs) {
            return true_pairs < other.true_pairs;
        }
        return soft_score < other.soft_score;
    }
};

std::vector<Enn> solve_beam_parallel(const Field& field, size_t beam_width, size_t max_depth) {
    const std::chrono::seconds TIME_LIMIT(210); // Giới hạn 2 phút : 120
    auto start_time = std::chrono::steady_clock::now();
    
    size_t size = field.size();
    size_t max_pairs = size * size / 2;
    
    auto all_moves = generate_all_moves(size);
    
    std::vector<BeamNode> beam;
    beam.reserve(beam_width);
    
    // Khởi tạo beam với trạng thái ban đầu
    Field start_field = field.clone();
    beam.push_back({
        start_field.pairs(),
        soft_score(start_field),
        start_field.get_hash(),
        std::move(start_field),
        {}
    });
    
    std::random_device rd;
    std::mt19937 gen(rd());
    
#ifdef _OPENMP
    // Thiết lập số thread (có thể điều chỉnh)
    int num_threads = omp_get_max_threads();
    if (num_threads == 0) {
        omp_set_num_threads(4); // Mặc định 4 threads nếu không detect được
    }
#endif
    
    for (size_t depth = 0; depth < max_depth; depth++) {
        // Kiểm tra thời gian
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
        if (elapsed >= TIME_LIMIT) {
            std::cout << "Đã hết thời gian 2 phút! Trả về kết quả tốt nhất hiện tại." << std::endl;
            if (!beam.empty()) {
                std::sort(beam.rbegin(), beam.rend());
                return beam[0].path;
            }
            return {};
        }
        
        std::vector<BeamNode> candidates;
        candidates.reserve(beam.size() * all_moves.size() / 4);
        
#ifdef _OPENMP
        // Song song hóa phần mở rộng
#pragma omp parallel
        {
            std::vector<BeamNode> local_candidates;
            local_candidates.reserve(512);
            std::unordered_set<uint64_t> local_seen;
            local_seen.reserve(2048);
            
#pragma omp for schedule(dynamic)
            for (size_t bi = 0; bi < beam.size(); bi++) {
                const BeamNode& node = beam[bi];
                
                for (const Enn& enn : all_moves) {
                    Field new_field = node.field.clone();
                    new_field.guide(enn);
                    
                    uint64_t h = new_field.get_hash();
                    if (local_seen.count(h)) continue;
                    local_seen.insert(h);
                    
                    size_t pairs = new_field.pairs();
                    // Tạm thời dùng pairs * 10 làm soft_score, sẽ tính chính xác sau
                    size_t sc = pairs * 10;
                    
                    std::vector<Enn> new_path = node.path;
                    new_path.push_back(enn);
                    
                    local_candidates.push_back({
                        pairs,
                        sc,
                        h,
                        std::move(new_field),
                        std::move(new_path)
                    });
                }
            }
            
#pragma omp critical
            {
                candidates.insert(candidates.end(),
                                  std::make_move_iterator(local_candidates.begin()),
                                  std::make_move_iterator(local_candidates.end()));
            }
        }
#else
        // Không có OpenMP, chạy tuần tự
        std::unordered_set<uint64_t> seen;
        seen.reserve(beam.size() * all_moves.size() / 4);
        
        for (const BeamNode& node : beam) {
            for (const Enn& enn : all_moves) {
                Field new_field = node.field.clone();
                new_field.guide(enn);
                
                uint64_t h = new_field.get_hash();
                if (seen.count(h)) continue;
                seen.insert(h);
                
                size_t pairs = new_field.pairs();
                // Tạm thời dùng pairs * 10 làm soft_score, sẽ tính chính xác sau
                size_t sc = pairs * 10;
                
                std::vector<Enn> new_path = node.path;
                new_path.push_back(enn);
                
                candidates.push_back({
                    pairs,
                    sc,
                    h,
                    std::move(new_field),
                    std::move(new_path)
                });
            }
        }
#endif
        
        if (candidates.empty()) break;
        
        // Sắp xếp theo pairs trước (nhanh hơn)
        std::sort(candidates.begin(), candidates.end(), 
                  [](const BeamNode& a, const BeamNode& b) {
                      return a.true_pairs > b.true_pairs;
                  });
        
        // Chỉ tính soft_score cho top candidates (tối đa beam_width * 3 để có buffer)
        size_t score_limit = std::min(beam_width * 3, candidates.size());
        for (size_t i = 0; i < score_limit; i++) {
            candidates[i].soft_score = soft_score(candidates[i].field);
        }
        
        // Sắp xếp lại top candidates với soft_score chính xác
        std::sort(candidates.begin(), candidates.begin() + score_limit,
                  [](const BeamNode& a, const BeamNode& b) {
                      if (a.true_pairs != b.true_pairs) {
                          return a.true_pairs > b.true_pairs;
                      }
                      return a.soft_score > b.soft_score;
                  });
        
        // Duy trì beam tốt nhất
        std::vector<BeamNode> next_beam;
        next_beam.reserve(beam_width);
        std::unordered_set<uint64_t> used;
        used.reserve(beam_width);
        
        size_t top_k = std::min(beam_width, candidates.size());
        for (size_t i = 0; i < top_k; i++) {
            if (used.insert(candidates[i].hash).second) {
                next_beam.push_back(std::move(candidates[i]));
            }
        }
        
        // Thêm đa dạng hóa (random sampling)
        size_t extra = std::max(static_cast<size_t>(5), beam_width / 20);
        std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
        
        for (size_t i = 0; i < extra && next_beam.size() < beam_width; i++) {
            size_t idx = dist(gen);
            if (used.insert(candidates[idx].hash).second) {
                next_beam.push_back(std::move(candidates[idx]));
            }
        }
        
        beam = std::move(next_beam);
        
        if (!beam.empty()) {
            std::cout << "Depth " << (depth + 1)
                      << " | bestPairs=" << beam[0].true_pairs
                      << " | softScore=" << beam[0].soft_score
                      << " | beamSize=" << beam.size();
#ifdef _OPENMP
            std::cout << " | threads=" << omp_get_max_threads();
#endif
            std::cout << std::endl;
            
            // Kiểm tra điều kiện dừng
            if (beam[0].true_pairs >= max_pairs) {
                std::cout << "\n✅ Tìm thấy giải pháp hoàn chỉnh!\n";
                std::cout << "Tổng số bước: " << beam[0].path.size() << "\n";
                std::cout << "Số cặp: " << beam[0].true_pairs << "/" << max_pairs << "\n";
                return beam[0].path;
            }
        }
    }
    
    // Trả về kết quả tốt nhất nếu không tìm thấy giải pháp hoàn chỉnh
    if (!beam.empty()) {
        std::sort(beam.rbegin(), beam.rend());
        const BeamNode& best = beam[0];
        std::cout << "\n⚠️ Không đạt tối đa, nhưng đây là trạng thái tốt nhất:\n";
        std::cout << "Tổng số bước: " << best.path.size() << "\n";
        std::cout << "Cặp: " << best.true_pairs << "/" << max_pairs << "\n";
        return best.path;
    }
    
    std::cout << "\n❌ Không tìm thấy giải pháp\n";
    return {};
}

// Tính điểm mềm với border bonus (phiên bản tối ưu với Manhattan distance)
// Khuyến khích các cặp gần viền để tạo không gian cho các cặp khác
size_t soft_score_with_border(const Field& field) {
    size_t n = field.size();
    size_t score = 0;
    
    // Lưu vị trí của mỗi entity (mỗi entity có 2 vị trí)
    std::vector<std::pair<size_t, size_t>> positions(n * n / 2);
    std::vector<bool> found(n * n / 2, false);
    
    // Duyệt một lần để lưu vị trí và tính điểm dựa trên Manhattan distance
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            uint16_t id = field(j, i).id;
            
            if (!found[id]) {
                // Lưu vị trí đầu tiên
                positions[id] = {j, i};
                found[id] = true;
            } else {
                // Đã tìm thấy cặp, tính khoảng cách Manhattan
                size_t j1 = positions[id].first;
                size_t i1 = positions[id].second;
                
                // Khoảng cách Manhattan (nhanh, chỉ cần phép cộng/trừ)
                size_t manhattan_dist = (j > j1 ? j - j1 : j1 - j) + (i > i1 ? i - i1 : i1 - i);
                
                // Tính border bonus cho cả 2 vị trí (lấy min để ưu tiên cặp gần viền)
                size_t dist1 = std::min({i1, j1, n - 1 - i1, n - 1 - j1});
                size_t dist2 = std::min({i, j, n - 1 - i, n - 1 - j});
                int border_bonus = static_cast<int>(std::max(0, 5 - 2 * static_cast<int>(std::min(dist1, dist2))));
                
                // Tính điểm dựa trên khoảng cách Manhattan
                if (manhattan_dist == 1) {
                    // Cặp kề trực tiếp
                    score += 5 + border_bonus;
                } else if (manhattan_dist == 2) {
                    // Cặp cách 2 ô (Manhattan) - tăng điểm để khuyến khích
                    score += 4 + border_bonus; // Tăng từ 3 lên 4, và border_bonus đầy đủ
                } else if (manhattan_dist == 3) {
                    // Cặp cách 3 ô (Manhattan) - tăng điểm
                    score += 2 + border_bonus / 2; // Tăng từ 1 lên 2
                } else if (manhattan_dist <= 4) {
                    // Cặp gần (cách <= 4)
                    score += 1 + border_bonus / 4;
                }
                
                // Reset để tránh tính lại
                found[id] = false;
            }
        }
    }
    
    // Thêm điểm cho các cặp kề đã được ghép (chỉ tính border bonus thêm)
    // Vì các cặp kề đã được tính trong phần trên với manhattan_dist == 1
    // Nhưng cần thêm border bonus riêng cho mỗi cặp kề
    size_t pairs = field.pairs();
    score += pairs * 5; // Điểm cơ bản cho các cặp đã ghép
    
    // Thêm border bonus cho các cặp kề (duyệt lại một lần nữa nhưng nhanh)
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            size_t dist_to_border = std::min({i, j, n - 1 - i, n - 1 - j});
            int border_bonus = static_cast<int>(std::max(0, 5 - 2 * static_cast<int>(dist_to_border)));
            
            // Chỉ thêm border bonus cho cặp kề (không tính lại điểm cơ bản)
            if (j + 1 < n && field(j + 1, i) == field(j, i)) {
                score += border_bonus;
            }
            if (i + 1 < n && field(j, i + 1) == field(j, i)) {
                score += border_bonus;
            }
        }
    }
    
    return score;
}

// Lấy danh sách các vị trí thuộc layer (theo spiral, giống around_coords_evolve)
std::vector<std::pair<size_t, size_t>> get_layer_positions(size_t n, size_t layer) {
    std::vector<std::pair<size_t, size_t>> positions;
    size_t k = layer * 2; // layer 0 -> k=0, layer 1 -> k=2, ...
    
    if (k >= n) return positions;
    
    // Top edge left -> right
    for (size_t j = k; j < n - k; j += 2) {
        if (k + 1 < n - k) {
            positions.emplace_back(k, j);
            if (j + 1 < n - k) {
                positions.emplace_back(k, j + 1);
            }
        }
    }
    
    // Right edge top -> bottom
    for (size_t i = k + 2; i < n - k; i += 2) {
        if (i + 1 < n - k) {
            positions.emplace_back(i, n - k - 1);
            positions.emplace_back(i + 1, n - k - 1);
        }
    }
    
    // Bottom edge right -> left
    for (size_t j = n - k - 3; j >= k; j -= 2) {
        if (n - k - 1 >= k + 1) {
            positions.emplace_back(n - k - 1, j + 1);
            positions.emplace_back(n - k - 1, j);
        }
    }
    
    // Left edge bottom -> top
    for (size_t i = n - k - 3; i >= k + 2; i -= 2) {
        if (i + 1 <= n - k - 1) {
            positions.emplace_back(i + 1, k);
            positions.emplace_back(i, k);
        }
    }
    
    return positions;
}

// Kiểm tra xem vị trí có thuộc layer không
bool is_position_in_layer(size_t n, size_t layer, size_t i, size_t j) {
    auto layer_positions = get_layer_positions(n, layer);
    for (const auto& pos : layer_positions) {
        if (pos.first == i && pos.second == j) {
            return true;
        }
    }
    return false;
}

// Kiểm tra xem layer đã hoàn thành chưa (tất cả cặp trên layer đã được ghép)
bool is_layer_complete(const Field& field, size_t layer) {
    size_t n = field.size();
    auto layer_positions = get_layer_positions(n, layer);
    
    if (layer_positions.empty()) return true;
    
    // Đếm số cặp trên layer đã được ghép
    size_t paired_count = 0;
    size_t total_positions = layer_positions.size();
    
    // Kiểm tra từng vị trí trên layer xem đã được ghép chưa
    std::vector<bool> checked(total_positions, false);
    
    for (size_t idx = 0; idx < layer_positions.size(); idx += 2) {
        if (idx + 1 >= layer_positions.size()) break;
        
        const auto& pos0 = layer_positions[idx];
        const auto& pos1 = layer_positions[idx + 1];
        
        // Kiểm tra xem 2 vị trí này có kề nhau và cùng entity không
        size_t manhattan = (pos0.first > pos1.first ? pos0.first - pos1.first : pos1.first - pos0.first) +
                          (pos0.second > pos1.second ? pos0.second - pos1.second : pos1.second - pos0.second);
        
        if (manhattan == 1 && field(pos0.second, pos0.first) == field(pos1.second, pos1.first)) {
            paired_count += 2;
            checked[idx] = true;
            checked[idx + 1] = true;
        }
    }
    
    // Layer hoàn thành nếu >= 90% vị trí đã được ghép thành cặp
    return paired_count * 10 >= total_positions * 9;
}

// Tính điểm mềm với border bonus v3: chỉ bonus khi CẢ 2 vị trí đều thuộc layer hiện tại
// Layer được định nghĩa theo spiral (giống around_coords_evolve)
size_t soft_score_with_border_v3(const Field& field, size_t current_layer = 0) {
    size_t n = field.size();
    size_t score = 0;
    
    // Lấy danh sách vị trí thuộc layer hiện tại
    auto layer_positions = get_layer_positions(n, current_layer);
    std::set<std::pair<size_t, size_t>> layer_set;
    for (const auto& pos : layer_positions) {
        layer_set.insert(pos);
    }
    
    // Kiểm tra xem vị trí có thuộc layer hiện tại không
    auto is_in_layer = [&](size_t i, size_t j) -> bool {
        return layer_set.count({i, j}) > 0;
    };
    
    // Lưu vị trí của mỗi entity
    std::vector<std::pair<size_t, size_t>> positions(n * n / 2);
    std::vector<bool> found(n * n / 2, false);
    
    // Duyệt một lần để lưu vị trí và tính điểm
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            uint16_t id = field(j, i).id;
            
            if (!found[id]) {
                positions[id] = {j, i};
                found[id] = true;
            } else {
                // Đã tìm thấy cặp
                size_t j1 = positions[id].first;
                size_t i1 = positions[id].second;
                
                // Khoảng cách Manhattan
                size_t manhattan_dist = (j > j1 ? j - j1 : j1 - j) + (i > i1 ? i - i1 : i1 - i);
                
                // Border bonus: chỉ khi CẢ 2 vị trí đều thuộc layer hiện tại
                int border_bonus = 0;
                if (is_in_layer(i1, j1) && is_in_layer(i, j)) {
                    // Cả 2 đều thuộc layer, bonus cao
                    border_bonus = 15;
                }
                
                // Tính điểm dựa trên khoảng cách Manhattan
                if (manhattan_dist == 1) {
                    score += 5 + border_bonus;
                } else if (manhattan_dist == 2) {
                    score += 3 + border_bonus / 2;
                } else if (manhattan_dist <= 3) {
                    score += 1 + border_bonus / 4;
                }
                
                found[id] = false;
            }
        }
    }
    
    // Thêm điểm cho các cặp kề đã được ghép
    size_t pairs = field.pairs();
    score += pairs * 5;
    
    // Thêm border bonus cho các cặp kề (chỉ khi cả 2 đều thuộc layer)
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            // Kiểm tra cặp ngang
            if (j + 1 < n && field(j + 1, i) == field(j, i)) {
                if (is_in_layer(i, j) && is_in_layer(i, j + 1)) {
                    score += 15; // Bonus cao cho cặp trên layer
                }
            }
            // Kiểm tra cặp dọc
            if (i + 1 < n && field(j, i + 1) == field(j, i)) {
                if (is_in_layer(i, j) && is_in_layer(i + 1, j)) {
                    score += 15; // Bonus cao cho cặp trên layer
                }
            }
        }
    }
    
    return score;
}

// ========== V4 Helper Functions ==========

// Lấy các vị trí ở biên của layer hiện tại (4 cạnh)
// Layer 0: biên ngoài cùng, Layer 1: biên tiếp theo (sau khi loại bỏ layer 0), ...
std::vector<std::pair<size_t, size_t>> get_border_positions_v4(size_t n, size_t layer) {
    std::vector<std::pair<size_t, size_t>> positions;
    size_t offset = layer; // Offset từ biên ngoài
    
    if (offset * 2 >= n) return positions; // Không còn layer nào
    
    size_t inner_size = n - 2 * offset;
    if (inner_size < 2) return positions; // Quá nhỏ
    
    // Top edge (i = offset, j từ offset đến n-offset-1)
    for (size_t j = offset; j < n - offset; j++) {
        positions.emplace_back(offset, j);
    }
    
    // Right edge (j = n-offset-1, i từ offset+1 đến n-offset-1) - bỏ qua góc đã thêm ở top
    for (size_t i = offset + 1; i < n - offset; i++) {
        positions.emplace_back(i, n - offset - 1);
    }
    
    // Bottom edge (i = n-offset-1, j từ n-offset-2 về offset) - bỏ qua góc đã thêm ở right
    if (n - offset - 2 >= offset) { // Tránh underflow
        for (size_t j = n - offset - 2; j >= offset && j < n; j--) {
            positions.emplace_back(n - offset - 1, j);
        }
    }
    
    // Left edge (j = offset, i từ n-offset-2 về offset+1) - bỏ qua góc đã thêm ở bottom và top
    if (n - offset - 2 > offset) { // Tránh underflow và tránh lặp góc
        for (size_t i = n - offset - 2; i > offset && i < n; i--) {
            positions.emplace_back(i, offset);
        }
    }
    
    return positions;
}

// Kiểm tra xem vị trí có phải góc không (4 góc của layer)
bool is_corner_v4(size_t n, size_t layer, size_t i, size_t j) {
    size_t offset = layer;
    if (offset * 2 >= n) return false;
    
    // 4 góc: (offset, offset), (offset, n-offset-1), (n-offset-1, n-offset-1), (n-offset-1, offset)
    return (i == offset && j == offset) ||
           (i == offset && j == n - offset - 1) ||
           (i == n - offset - 1 && j == n - offset - 1) ||
           (i == n - offset - 1 && j == offset);
}

// Kiểm tra xem vị trí có ở biên của layer không
bool is_border_position_v4(size_t n, size_t layer, size_t i, size_t j) {
    size_t offset = layer;
    if (offset * 2 >= n) return false;
    
    // Ở biên nếu: i == offset (top), i == n-offset-1 (bottom), 
    //              j == offset (left), j == n-offset-1 (right)
    return (i == offset || i == n - offset - 1 || 
            j == offset || j == n - offset - 1);
}

// Kiểm tra xem cặp có cả 2 phần tử đều ở biên không
bool is_border_pair_v4(size_t n, size_t layer, size_t i1, size_t j1, size_t i2, size_t j2) {
    return is_border_position_v4(n, layer, i1, j1) && 
           is_border_position_v4(n, layer, i2, j2);
}

// Kiểm tra xem layer đã hoàn thành chưa (đủ 4 cạnh đã có cặp)
// Hoàn thành nếu >= 90% các vị trí trên biên đã được ghép thành cặp
bool is_layer_complete_v4(const Field& field, size_t layer) {
    size_t n = field.size();
    auto border_positions = get_border_positions_v4(n, layer);
    
    if (border_positions.empty()) return true;
    
    // Đếm số cặp trên biên đã được ghép
    size_t paired_count = 0;
    std::vector<bool> checked(border_positions.size(), false);
    
    for (size_t idx = 0; idx < border_positions.size(); idx++) {
        if (checked[idx]) continue;
        
        const auto& pos = border_positions[idx];
        uint16_t id = field(pos.second, pos.first).id;
        
        // Tìm cặp của id này trên biên
        for (size_t idx2 = idx + 1; idx2 < border_positions.size(); idx2++) {
            if (checked[idx2]) continue;
            
            const auto& pos2 = border_positions[idx2];
            if (field(pos2.second, pos2.first).id == id) {
                // Kiểm tra xem có kề nhau không
                size_t manhattan = (pos.first > pos2.first ? pos.first - pos2.first : pos2.first - pos.first) +
                                  (pos.second > pos2.second ? pos.second - pos2.second : pos2.second - pos.second);
                if (manhattan == 1) {
                    paired_count += 2;
                    checked[idx] = true;
                    checked[idx2] = true;
                    break;
                }
            }
        }
    }
    
    // Layer hoàn thành nếu >= 90% vị trí đã được ghép
    return paired_count * 10 >= border_positions.size() * 9;
}

// Tính điểm mềm với border bonus v4: ưu tiên các cặp ở biên, đặc biệt là góc
size_t soft_score_with_border_v4(const Field& field, size_t current_layer) {
    size_t n = field.size();
    size_t score = 0;
    
    // Lấy danh sách vị trí ở biên của layer hiện tại
    auto border_positions = get_border_positions_v4(n, current_layer);
    std::set<std::pair<size_t, size_t>> border_set;
    for (const auto& pos : border_positions) {
        border_set.insert(pos);
    }
    
    // Kiểm tra xem vị trí có ở biên không
    auto is_on_border = [&](size_t i, size_t j) -> bool {
        return border_set.count({i, j}) > 0;
    };
    
    // Lưu vị trí của mỗi entity
    std::vector<std::pair<size_t, size_t>> positions(n * n / 2);
    std::vector<bool> found(n * n / 2, false);
    
    // Duyệt một lần để lưu vị trí và tính điểm
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            uint16_t id = field(j, i).id;
            
            if (!found[id]) {
                positions[id] = {j, i};
                found[id] = true;
            } else {
                // Đã tìm thấy cặp
                size_t j1 = positions[id].first;
                size_t i1 = positions[id].second;
                
                // Khoảng cách Manhattan
                size_t manhattan_dist = (j > j1 ? j - j1 : j1 - j) + (i > i1 ? i - i1 : i1 - i);
                
                // Kiểm tra xem có phải cặp ở biên không
                bool both_on_border = is_on_border(i1, j1) && is_on_border(i, j);
                bool is_corner1 = is_corner_v4(n, current_layer, i1, j1);
                bool is_corner2 = is_corner_v4(n, current_layer, i, j);
                bool both_corners = is_corner1 && is_corner2;
                
                // Tính điểm với bonus đặc biệt
                int border_bonus = 0;
                if (both_corners) {
                    border_bonus = 50; // Bonus rất cao cho cặp ở góc
                } else if (both_on_border) {
                    border_bonus = 30; // Bonus cao cho cặp ở biên
                } else if (is_corner1 || is_corner2) {
                    border_bonus = 15; // Bonus trung bình nếu 1 trong 2 ở góc
                }
                
                // Tính điểm dựa trên khoảng cách Manhattan
                if (manhattan_dist == 1) {
                    score += 5 + border_bonus;
                } else if (manhattan_dist == 2) {
                    score += 4 + border_bonus / 2;
                } else if (manhattan_dist == 3) {
                    score += 2 + border_bonus / 3;
                } else if (manhattan_dist <= 4) {
                    score += 1 + border_bonus / 4;
                }
                
                found[id] = false;
            }
        }
    }
    
    // Thêm điểm cho các cặp kề đã được ghép
    size_t pairs = field.pairs();
    score += pairs * 5;
    
    // Thêm border bonus đặc biệt cho các cặp kề ở biên
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            // Kiểm tra cặp ngang
            if (j + 1 < n && field(j + 1, i) == field(j, i)) {
                bool both_on_border = is_on_border(i, j) && is_on_border(i, j + 1);
                bool both_corners = (is_corner_v4(n, current_layer, i, j) && 
                                    is_corner_v4(n, current_layer, i, j + 1));
                if (both_corners) {
                    score += 50;
                } else if (both_on_border) {
                    score += 30;
                }
            }
            // Kiểm tra cặp dọc
            if (i + 1 < n && field(j, i + 1) == field(j, i)) {
                bool both_on_border = is_on_border(i, j) && is_on_border(i + 1, j);
                bool both_corners = (is_corner_v4(n, current_layer, i, j) && 
                                    is_corner_v4(n, current_layer, i + 1, j));
                if (both_corners) {
                    score += 50;
                } else if (both_on_border) {
                    score += 30;
                }
            }
        }
    }
    
    return score;
}

// Sinh tất cả các thao tác có thể (bao gồm cả k = n)
std::vector<Enn> generate_all_moves_full(size_t size) {
    std::vector<Enn> moves;
    moves.reserve(size * size * size);
    
    // Bao gồm cả k = n (khác với generate_all_moves)
    for (size_t k = 2; k <= size; k++) {
        for (size_t i = 0; i + k <= size; i++) {
            for (size_t j = 0; j + k <= size; j++) {
                moves.push_back(Enn::new_enn(j, i, k));
            }
        }
    }
    
    return moves;
}

std::vector<Enn> solve_beam_parallel_v2(const Field& field, size_t beam_width, size_t max_depth) {
    const std::chrono::seconds TIME_LIMIT(210); // Giới hạn 2 phút
    auto start_time = std::chrono::steady_clock::now();
    
    size_t size = field.size();
    size_t max_pairs = size * size / 2;
    
    auto all_moves = generate_all_moves_full(size);
    
    std::vector<BeamNode> beam;
    beam.reserve(beam_width);
    
    // Khởi tạo beam với trạng thái ban đầu
    Field start_field = field.clone();
    beam.push_back({
        start_field.pairs(),
        soft_score_with_border(start_field),
        start_field.get_hash(),
        std::move(start_field),
        {}
    });
    
    std::random_device rd;
    std::mt19937 gen(rd());
    
#ifdef _OPENMP
    // Thiết lập số thread
    int num_threads = omp_get_max_threads();
    if (num_threads == 0) {
        omp_set_num_threads(4);
    }
#endif
    
    for (size_t depth = 0; depth < max_depth; depth++) {
        // Kiểm tra thời gian
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
        if (elapsed >= TIME_LIMIT) {
            std::cout << "Đã hết thời gian 2 phút! Trả về kết quả tốt nhất hiện tại." << std::endl;
            if (!beam.empty()) {
                std::sort(beam.rbegin(), beam.rend());
                return beam[0].path;
            }
            return {};
        }
        
        std::vector<BeamNode> candidates;
        candidates.reserve(beam.size() * all_moves.size() / 6 );
        
#ifdef _OPENMP
        // Song song hóa phần mở rộng
#pragma omp parallel
        {
            std::vector<BeamNode> local_candidates;
            local_candidates.reserve(512); //1024
            std::unordered_set<uint64_t> local_seen;
            local_seen.reserve(2048);
            
#pragma omp for schedule(dynamic)
            for (size_t bi = 0; bi < beam.size(); bi++) {
                const BeamNode& node = beam[bi];
                
                for (const Enn& enn : all_moves) {
                    Field new_field = node.field.clone();
                    new_field.guide(enn);
                    
                    uint64_t h = new_field.get_hash();
                    if (local_seen.count(h)) continue;
                    local_seen.insert(h);
                    
                    size_t pairs = new_field.pairs();
                    // Tạm thời dùng pairs * 10, sẽ tính soft_score chính xác sau
                    size_t sc = pairs * 10;
                    
                    std::vector<Enn> new_path = node.path;
                    new_path.push_back(enn);
                    
                    local_candidates.push_back({
                        pairs,
                        sc,
                        h,
                        std::move(new_field),
                        std::move(new_path)
                    });
                }
            }
            
#pragma omp critical
            {
                candidates.insert(candidates.end(),
                                  std::make_move_iterator(local_candidates.begin()),
                                  std::make_move_iterator(local_candidates.end()));
            }
        }
#else
        // Không có OpenMP, chạy tuần tự
        std::unordered_set<uint64_t> seen;
        seen.reserve(beam.size() * all_moves.size() / 4);
        
        for (const BeamNode& node : beam) {
            for (const Enn& enn : all_moves) {
                Field new_field = node.field.clone();
                new_field.guide(enn);
                
                uint64_t h = new_field.get_hash();
                if (seen.count(h)) continue;
                seen.insert(h);
                
                size_t pairs = new_field.pairs();
                size_t sc = pairs * 10;
                
                std::vector<Enn> new_path = node.path;
                new_path.push_back(enn);
                
                candidates.push_back({
                    pairs,
                    sc,
                    h,
                    std::move(new_field),
                    std::move(new_path)
                });
            }
        }
#endif
        
        if (candidates.empty()) break;
        
        // Sắp xếp theo pairs trước (nhanh hơn)
        std::sort(candidates.begin(), candidates.end(), 
                  [](const BeamNode& a, const BeamNode& b) {
                      return a.true_pairs > b.true_pairs;
                  });
        
        // Chỉ tính soft_score cho top candidates (tối đa beam_width * 3)
        size_t score_limit = std::min(beam_width * 3, candidates.size());
        for (size_t i = 0; i < score_limit; i++) {
            candidates[i].soft_score = soft_score_with_border(candidates[i].field);
        }
        
        // Sắp xếp lại top candidates với soft_score chính xác
        std::sort(candidates.begin(), candidates.begin() + score_limit,
                  [](const BeamNode& a, const BeamNode& b) {
                      if (a.true_pairs != b.true_pairs) {
                          return a.true_pairs > b.true_pairs;
                      }
                      return a.soft_score > b.soft_score;
                  });
        
        // Duy trì beam tốt nhất
        std::vector<BeamNode> next_beam;
        next_beam.reserve(beam_width);
        std::unordered_set<uint64_t> used;
        used.reserve(beam_width);
        
        size_t top_k = std::min(beam_width, candidates.size());
        for (size_t i = 0; i < top_k; i++) {
            if (used.insert(candidates[i].hash).second) {
                next_beam.push_back(std::move(candidates[i]));
            }
        }
        
        // Thêm đa dạng hóa (random sampling)
        size_t extra = std::max(static_cast<size_t>(5), beam_width / 20);
        std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
        
        for (size_t i = 0; i < extra && next_beam.size() < beam_width; i++) {
            size_t idx = dist(gen);
            if (used.insert(candidates[idx].hash).second) {
                next_beam.push_back(std::move(candidates[idx]));
            }
        }
        
        beam = std::move(next_beam);
        
        if (!beam.empty()) {
            std::cout << "Depth " << (depth + 1)
                      << " | bestPairs=" << beam[0].true_pairs
                      << " | softScore=" << beam[0].soft_score
                      << " | beamSize=" << beam.size();
#ifdef _OPENMP
            std::cout << " | threads=" << omp_get_max_threads();
#endif
            std::cout << std::endl;
            
            // Kiểm tra điều kiện dừng
            if (beam[0].true_pairs >= max_pairs) {
                std::cout << "\n✅ Tìm thấy giải pháp hoàn chỉnh!\n";
                std::cout << "Tổng số bước: " << beam[0].path.size() << "\n";
                std::cout << "Số cặp: " << beam[0].true_pairs << "/" << max_pairs << "\n";
                return beam[0].path;
            }
        }
    }
    
    // Trả về kết quả tốt nhất nếu không tìm thấy giải pháp hoàn chỉnh
    if (!beam.empty()) {
        std::sort(beam.rbegin(), beam.rend());
        const BeamNode& best = beam[0];
        std::cout << "\n⚠️ Không đạt tối đa, nhưng đây là trạng thái tốt nhất:\n";
        std::cout << "Tổng số bước: " << best.path.size() << "\n";
        std::cout << "Cặp: " << best.true_pairs << "/" << max_pairs << "\n";
        return best.path;
    }
    
    std::cout << "\n❌ Không tìm thấy giải pháp\n";
    return {};
}

std::vector<Enn> solve_beam_parallel_v3(const Field& field, size_t beam_width, size_t max_depth) {
    const std::chrono::seconds TIME_LIMIT(210); // Giới hạn 2 phút
    auto start_time = std::chrono::steady_clock::now();
    
    size_t size = field.size();
    size_t max_pairs = size * size / 2;
    
    auto all_moves = generate_all_moves_full(size);
    
    std::vector<BeamNode> beam;
    beam.reserve(beam_width);
    
    // Khởi tạo beam với trạng thái ban đầu
    Field start_field = field.clone();
    beam.push_back({
        start_field.pairs(),
        soft_score_with_border(start_field), // Dùng hàm đơn giản như v2
        start_field.get_hash(),
        std::move(start_field),
        {}
    });
    
    // Theo dõi layer completion - chia thành các layer dựa trên số cặp
    size_t max_layers = size / 2;
    std::vector<size_t> layer_targets;
    for (size_t l = 0; l < max_layers; l++) {
        // Mỗi layer tương ứng với một phần của border
        // Layer 0: 0-25%, Layer 1: 25-50%, ...
        size_t layer_pairs = (max_pairs * (l + 1)) / max_layers;
        layer_targets.push_back(layer_pairs);
    }
    size_t last_reported_layer = 0;
    
    // Theo dõi để phát hiện khi bị stuck ở local optima
    size_t best_pairs_so_far = 0;
    size_t stuck_depth = 0;
    const size_t stuck_threshold = 15; // Nếu không cải thiện trong 15 depth thì bị stuck
    
    std::random_device rd;
    std::mt19937 gen(rd());
    
#ifdef _OPENMP
    // Thiết lập số thread
    int num_threads = omp_get_max_threads();
    if (num_threads == 0) {
        omp_set_num_threads(4);
    }
#endif
    
    for (size_t depth = 0; depth < max_depth; depth++) {
        // Kiểm tra thời gian
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
        if (elapsed >= TIME_LIMIT) {
            std::cout << "Đã hết thời gian 2 phút! Trả về kết quả tốt nhất hiện tại." << std::endl;
            if (!beam.empty()) {
                std::sort(beam.rbegin(), beam.rend());
                return beam[0].path;
            }
            return {};
        }
        
        std::vector<BeamNode> candidates;
        // Giới hạn số lượng candidates - giảm khi bị stuck để tăng chất lượng
        size_t max_candidates = std::min(beam_width * 50, static_cast<size_t>(50000));
        if (stuck_depth > stuck_threshold) {
            // Khi bị stuck, giảm số candidates nhưng tăng đa dạng
            max_candidates = std::min(beam_width * 30, static_cast<size_t>(30000));
        }
        candidates.reserve(std::min(beam.size() * all_moves.size() / 10, max_candidates));
        
#ifdef _OPENMP
        // Song song hóa phần mở rộng
#pragma omp parallel
        {
            std::vector<BeamNode> local_candidates;
            local_candidates.reserve(2024); // Giảm reserve để tránh hết bộ nhớ
            std::unordered_set<uint64_t> local_seen;
            local_seen.reserve(2048);
            
#pragma omp for schedule(dynamic)
            for (size_t bi = 0; bi < beam.size(); bi++) {
                const BeamNode& node = beam[bi];
                
                // Khi bị stuck, giảm số moves xử lý nhưng tăng chất lượng
                size_t moves_limit = all_moves.size();
                if (stuck_depth > stuck_threshold) {
                    // Chỉ xử lý một phần moves khi bị stuck để tăng chất lượng
                    moves_limit = all_moves.size() / 2;
                }
                
                for (size_t mi = 0; mi < moves_limit; mi++) {
                    const Enn& enn = all_moves[mi];
                    Field new_field = node.field.clone();
                    new_field.guide(enn);
                    
                    uint64_t h = new_field.get_hash();
                    if (local_seen.count(h)) continue;
                    local_seen.insert(h);
                    
                    size_t pairs = new_field.pairs();
                    // Tạm thời dùng pairs * 10, sẽ tính soft_score chính xác sau
                    size_t sc = pairs * 10;
                    
                    std::vector<Enn> new_path = node.path;
                    new_path.push_back(enn);
                    
                    local_candidates.push_back({
                        pairs,
                        sc,
                        h,
                        std::move(new_field),
                        std::move(new_path)
                    });
                    
                    // Giới hạn số candidates để tránh hết bộ nhớ
                    if (local_candidates.size() >= 512) break;
                }
                
                // Giới hạn số moves xử lý
                if (local_candidates.size() >= 512) break;
            }
            
#pragma omp critical
            {
                if (candidates.size() < max_candidates) {
                    candidates.insert(candidates.end(),
                                      std::make_move_iterator(local_candidates.begin()),
                                      std::make_move_iterator(local_candidates.end()));
                }
            }
        }
#else
        // Không có OpenMP, chạy tuần tự
        std::unordered_set<uint64_t> seen;
        seen.reserve(beam.size() * all_moves.size() / 10);
        
        for (const BeamNode& node : beam) {
            if (candidates.size() >= max_candidates) break;
            
            // Khi bị stuck, giảm số moves xử lý
            size_t moves_limit = all_moves.size();
            if (stuck_depth > stuck_threshold) {
                moves_limit = all_moves.size() / 2;
            }
            
            for (size_t mi = 0; mi < moves_limit; mi++) {
                if (candidates.size() >= max_candidates) break;
                
                const Enn& enn = all_moves[mi];
                Field new_field = node.field.clone();
                new_field.guide(enn);
                
                uint64_t h = new_field.get_hash();
                if (seen.count(h)) continue;
                seen.insert(h);
                
                size_t pairs = new_field.pairs();
                size_t sc = pairs * 10;
                
                std::vector<Enn> new_path = node.path;
                new_path.push_back(enn);
                
                candidates.push_back({
                    pairs,
                    sc,
                    h,
                    std::move(new_field),
                    std::move(new_path)
                });
            }
        }
#endif
        
        if (candidates.empty()) break;
        
        // Sắp xếp theo pairs trước (nhanh hơn)
        std::sort(candidates.begin(), candidates.end(), 
                  [](const BeamNode& a, const BeamNode& b) {
                      return a.true_pairs > b.true_pairs;
                  });
        
        // Tính soft_score cho nhiều candidates hơn để tìm được giải pháp tốt hơn
        // Tăng score_limit khi gần đạt max_pairs để tìm giải pháp cuối cùng
        size_t current_best_pairs = candidates.empty() ? 0 : candidates[0].true_pairs;
        size_t score_limit_multiplier = (current_best_pairs * 10 >= max_pairs * 9) ? 5 : 3; // Tăng khi gần đạt 90%
        size_t score_limit = std::min(beam_width * score_limit_multiplier, candidates.size());
        
        for (size_t i = 0; i < score_limit; i++) {
            candidates[i].soft_score = soft_score_with_border(candidates[i].field);
        }
        
        // Sắp xếp lại top candidates với soft_score chính xác
        std::sort(candidates.begin(), candidates.begin() + score_limit,
                  [](const BeamNode& a, const BeamNode& b) {
                      if (a.true_pairs != b.true_pairs) {
                          return a.true_pairs > b.true_pairs;
                      }
                      return a.soft_score > b.soft_score;
                  });
        
        // Duy trì beam tốt nhất
        std::vector<BeamNode> next_beam;
        next_beam.reserve(beam_width);
        std::unordered_set<uint64_t> used;
        used.reserve(beam_width);
        
        // Chọn top candidates - tăng số lượng khi gần đạt max
        size_t top_k = std::min(beam_width, candidates.size());
        if (current_best_pairs * 10 >= max_pairs * 9) {
            // Khi gần đạt 90%, giữ nhiều candidates hơn
            top_k = std::min(beam_width, score_limit);
        }
        
        for (size_t i = 0; i < top_k; i++) {
            if (used.insert(candidates[i].hash).second) {
                next_beam.push_back(std::move(candidates[i]));
            }
        }
        
        // Thêm đa dạng hóa - tăng mạnh khi bị stuck hoặc gần đạt max
        size_t extra_base = 3;
        if (stuck_depth > stuck_threshold) {
            // Khi bị stuck, tăng đa dạng hóa mạnh để thoát khỏi local optima
            extra_base = beam_width / 4; // Tăng đáng kể
        } else if (current_best_pairs * 10 >= max_pairs * 9) {
            extra_base = 10;
        }
        size_t extra = std::max(extra_base, beam_width / 20);
        
        // Khi bị stuck, chọn random từ nhiều phần của candidates (không chỉ top)
        if (stuck_depth > stuck_threshold && candidates.size() > 100) {
            // Chia candidates thành các nhóm và chọn từ mỗi nhóm
            size_t group_size = candidates.size() / 10;
            for (size_t g = 0; g < 10 && next_beam.size() < beam_width; g++) {
                size_t start = g * group_size;
                size_t end = std::min(start + group_size, candidates.size());
                if (start < end) {
                    std::uniform_int_distribution<size_t> group_dist(start, end - 1);
                    size_t idx = group_dist(gen);
                    if (used.insert(candidates[idx].hash).second) {
                        next_beam.push_back(std::move(candidates[idx]));
                    }
                }
            }
        } else {
            // Random sampling bình thường
            std::uniform_int_distribution<size_t> dist(0, std::min(candidates.size() - 1, max_candidates - 1));
            for (size_t i = 0; i < extra && next_beam.size() < beam_width; i++) {
                size_t idx = dist(gen);
                if (used.insert(candidates[idx].hash).second) {
                    next_beam.push_back(std::move(candidates[idx]));
                }
            }
        }
        
        beam = std::move(next_beam);
        
        if (!beam.empty()) {
            // Kiểm tra xem có cải thiện không
            if (beam[0].true_pairs > best_pairs_so_far) {
                best_pairs_so_far = beam[0].true_pairs;
                stuck_depth = 0; // Reset counter
            } else {
                stuck_depth++; // Tăng counter khi không cải thiện
            }
            
            std::cout << "Depth " << (depth + 1)
                      << " | bestPairs=" << beam[0].true_pairs
                      << " | softScore=" << beam[0].soft_score
                      << " | beamSize=" << beam.size();
            if (stuck_depth > 6) {
                std::cout << " | STUCK (diversifying)";
            }
#ifdef _OPENMP
            std::cout << " | threads=" << omp_get_max_threads();
#endif
            std::cout << std::endl;
            
            // Kiểm tra xem đã hoàn thành layer nào chưa
            size_t current_pairs = beam[0].true_pairs;
            for (size_t l = last_reported_layer; l < layer_targets.size(); l++) {
                if (current_pairs >= layer_targets[l]) {
                    std::cout << "\n✅ Layer " << l << " hoàn thành! (pairs: " 
                              << current_pairs << "/" << max_pairs << ")" << std::endl;
                    std::cout << "Ma trận hiện tại:" << std::endl;
                    for (size_t i = 0; i < size; i++) {
                        for (size_t j = 0; j < size; j++) {
                            std::cout << std::setw(3) << beam[0].field(j, i).id << " ";
                        }
                        std::cout << std::endl;
                    }
                    std::cout << std::endl;
                    last_reported_layer = l + 1;
                    break;
                }
            }
            
            // Kiểm tra điều kiện dừng
            if (beam[0].true_pairs >= max_pairs) {
                std::cout << "\n✅ Tìm thấy giải pháp hoàn chỉnh!\n";
                std::cout << "Tổng số bước: " << beam[0].path.size() << "\n";
                std::cout << "Số cặp: " << beam[0].true_pairs << "/" << max_pairs << "\n";
                return beam[0].path;
            }
        }
    }
    
    // Nếu chưa đạt 100% nhưng đã gần (>= 90%), thử tiếp tục với beam nhỏ hơn nhưng depth sâu hơn
    if (!beam.empty()) {
        std::sort(beam.rbegin(), beam.rend());
        const BeamNode& best = beam[0];
        
        if (best.true_pairs * 10 >= max_pairs * 9 && best.true_pairs < max_pairs) {
            std::cout << "\n⚠️ Đạt " << best.true_pairs << "/" << max_pairs 
                      << " cặp, tiếp tục tìm với beam nhỏ hơn nhưng depth sâu hơn...\n";
            
            // Tiếp tục với beam nhỏ hơn nhưng depth sâu hơn
            std::vector<BeamNode> refined_beam;
            refined_beam.reserve(beam_width / 2);
            
            // Chọn top candidates từ beam hiện tại
            for (size_t i = 0; i < std::min(beam_width / 2, beam.size()); i++) {
                refined_beam.push_back(beam[i]);
            }
            
            // Tiếp tục tìm với depth sâu hơn
            for (size_t depth = max_depth; depth < max_depth + 100; depth++) {
                auto current_time = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
                if (elapsed >= TIME_LIMIT) break;
                
                std::vector<BeamNode> candidates;
                candidates.reserve(refined_beam.size() * all_moves.size() / 20);
                
                for (const BeamNode& node : refined_beam) {
                    if (candidates.size() >= 20000) break; // Giới hạn để tránh hết bộ nhớ
                    
                    for (const Enn& enn : all_moves) {
                        if (candidates.size() >= 20000) break;
                        
                        Field new_field = node.field.clone();
                        new_field.guide(enn);
                        
                        uint64_t h = new_field.get_hash();
                        
                        size_t pairs = new_field.pairs();
                        size_t sc = soft_score_with_border(new_field);
                        
                        std::vector<Enn> new_path = node.path;
                        new_path.push_back(enn);
                        
                        candidates.push_back({
                            pairs,
                            sc,
                            h,
                            std::move(new_field),
                            std::move(new_path)
                        });
                        
                        if (pairs >= max_pairs) {
                            std::cout << "\n✅ Tìm thấy giải pháp hoàn chỉnh trong phase 2!\n";
                            return new_path;
                        }
                    }
                }
                
                if (candidates.empty()) break;
                
                std::sort(candidates.begin(), candidates.end(),
                          [](const BeamNode& a, const BeamNode& b) {
                              if (a.true_pairs != b.true_pairs) {
                                  return a.true_pairs > b.true_pairs;
                              }
                              return a.soft_score > b.soft_score;
                          });
                
                refined_beam.clear();
                std::unordered_set<uint64_t> used;
                for (size_t i = 0; i < std::min(beam_width / 2, candidates.size()); i++) {
                    if (used.insert(candidates[i].hash).second) {
                        refined_beam.push_back(std::move(candidates[i]));
                    }
                }
                
                if (!refined_beam.empty() && refined_beam[0].true_pairs >= max_pairs) {
                    std::cout << "\n✅ Tìm thấy giải pháp hoàn chỉnh trong phase 2!\n";
                    return refined_beam[0].path;
                }
            }
        }
        
        std::cout << "\n⚠️ Không đạt tối đa, nhưng đây là trạng thái tốt nhất:\n";
        std::cout << "Tổng số bước: " << best.path.size() << "\n";
        std::cout << "Cặp: " << best.true_pairs << "/" << max_pairs << "\n";
        return best.path;
    }
    
    std::cout << "\n❌ Không tìm thấy giải pháp\n";
    return {};
}

std::vector<Enn> solve_beam_parallel_v4(const Field& field, size_t beam_width, size_t max_depth) {
    const std::chrono::seconds TIME_LIMIT(210); // Giới hạn 2 phút
    auto start_time = std::chrono::steady_clock::now();
    
    size_t size = field.size();
    size_t max_pairs = size * size / 2;
    
    auto all_moves = generate_all_moves_full(size);
    
    std::vector<BeamNode> beam;
    beam.reserve(beam_width);
    
    // Khởi tạo beam với trạng thái ban đầu
    Field start_field = field.clone();
    size_t current_layer = 0;
    beam.push_back({
        start_field.pairs(),
        soft_score_with_border_v4(start_field, current_layer),
        start_field.get_hash(),
        std::move(start_field),
        {}
    });
    
    std::random_device rd;
    std::mt19937 gen(rd());
    
#ifdef _OPENMP
    // Thiết lập số thread
    int num_threads = omp_get_max_threads();
    if (num_threads == 0) {
        omp_set_num_threads(4);
    }
#endif
    
    // Tính số layer tối đa (từ ngoài vào trong)
    size_t max_layers = (size + 1) / 2;
    size_t last_reported_layer = 0;
    
    for (size_t depth = 0; depth < max_depth; depth++) {
        // Kiểm tra thời gian
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time);
        if (elapsed >= TIME_LIMIT) {
            std::cout << "Đã hết thời gian 2 phút! Trả về kết quả tốt nhất hiện tại." << std::endl;
            if (!beam.empty()) {
                std::sort(beam.rbegin(), beam.rend());
                return beam[0].path;
            }
            return {};
        }
        
        // Kiểm tra xem layer hiện tại đã hoàn thành chưa
        if (!beam.empty() && current_layer < max_layers) {
            std::sort(beam.rbegin(), beam.rend());
            if (is_layer_complete_v4(beam[0].field, current_layer)) {
                std::cout << "\n✅ Layer " << current_layer << " hoàn thành! (biên ngoài)" << std::endl;
                std::cout << "Ma trận hiện tại:" << std::endl;
                for (size_t i = 0; i < size; i++) {
                    for (size_t j = 0; j < size; j++) {
                        std::cout << std::setw(3) << beam[0].field(j, i).id << " ";
                    }
                    std::cout << std::endl;
                }
                std::cout << std::endl;
                
                // Cập nhật layer mới (biên tiếp theo)
                current_layer++;
                last_reported_layer = current_layer;
                
                // Cập nhật soft_score cho tất cả nodes trong beam với layer mới
                for (auto& node : beam) {
                    node.soft_score = soft_score_with_border_v4(node.field, current_layer);
                }
                std::sort(beam.rbegin(), beam.rend());
            }
        }
        
        std::vector<BeamNode> candidates;
        candidates.reserve(beam.size() * all_moves.size() / 6);
        
#ifdef _OPENMP
        // Song song hóa phần mở rộng
#pragma omp parallel
        {
            std::vector<BeamNode> local_candidates;
            local_candidates.reserve(512);
            std::unordered_set<uint64_t> local_seen;
            local_seen.reserve(2048);
            
#pragma omp for schedule(dynamic)
            for (size_t bi = 0; bi < beam.size(); bi++) {
                const BeamNode& node = beam[bi];
                
                for (const Enn& enn : all_moves) {
                    Field new_field = node.field.clone();
                    new_field.guide(enn);
                    
                    uint64_t h = new_field.get_hash();
                    if (local_seen.count(h)) continue;
                    local_seen.insert(h);
                    
                    size_t pairs = new_field.pairs();
                    // Tạm thời dùng pairs * 10, sẽ tính soft_score chính xác sau
                    size_t sc = pairs * 10;
                    
                    std::vector<Enn> new_path = node.path;
                    new_path.push_back(enn);
                    
                    local_candidates.push_back({
                        pairs,
                        sc,
                        h,
                        std::move(new_field),
                        std::move(new_path)
                    });
                }
            }
            
#pragma omp critical
            {
                candidates.insert(candidates.end(),
                                  std::make_move_iterator(local_candidates.begin()),
                                  std::make_move_iterator(local_candidates.end()));
            }
        }
#else
        // Không có OpenMP, chạy tuần tự
        std::unordered_set<uint64_t> seen;
        seen.reserve(beam.size() * all_moves.size() / 4);
        
        for (const BeamNode& node : beam) {
            for (const Enn& enn : all_moves) {
                Field new_field = node.field.clone();
                new_field.guide(enn);
                
                uint64_t h = new_field.get_hash();
                if (seen.count(h)) continue;
                seen.insert(h);
                
                size_t pairs = new_field.pairs();
                size_t sc = pairs * 10;
                
                std::vector<Enn> new_path = node.path;
                new_path.push_back(enn);
                
                candidates.push_back({
                    pairs,
                    sc,
                    h,
                    std::move(new_field),
                    std::move(new_path)
                });
            }
        }
#endif
        
        if (candidates.empty()) break;
        
        // Sắp xếp theo pairs trước (nhanh hơn)
        std::sort(candidates.begin(), candidates.end(), 
                  [](const BeamNode& a, const BeamNode& b) {
                      return a.true_pairs > b.true_pairs;
                  });
        
        // Chỉ tính soft_score cho top candidates (tối đa beam_width * 3)
        size_t score_limit = std::min(beam_width * 3, candidates.size());
        for (size_t i = 0; i < score_limit; i++) {
            candidates[i].soft_score = soft_score_with_border_v4(candidates[i].field, current_layer);
        }
        
        // Sắp xếp lại top candidates với soft_score chính xác
        std::sort(candidates.begin(), candidates.begin() + score_limit,
                  [](const BeamNode& a, const BeamNode& b) {
                      if (a.true_pairs != b.true_pairs) {
                          return a.true_pairs > b.true_pairs;
                      }
                      return a.soft_score > b.soft_score;
                  });
        
        // Duy trì beam tốt nhất
        std::vector<BeamNode> next_beam;
        next_beam.reserve(beam_width);
        std::unordered_set<uint64_t> used;
        used.reserve(beam_width);
        
        size_t top_k = std::min(beam_width, candidates.size());
        for (size_t i = 0; i < top_k; i++) {
            if (used.insert(candidates[i].hash).second) {
                next_beam.push_back(std::move(candidates[i]));
            }
        }
        
        // Thêm đa dạng hóa (random sampling)
        size_t extra = std::max(static_cast<size_t>(5), beam_width / 20);
        std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
        
        for (size_t i = 0; i < extra && next_beam.size() < beam_width; i++) {
            size_t idx = dist(gen);
            if (used.insert(candidates[idx].hash).second) {
                next_beam.push_back(std::move(candidates[idx]));
            }
        }
        
        beam = std::move(next_beam);
        
        if (!beam.empty()) {
            std::sort(beam.rbegin(), beam.rend());
            std::cout << "Depth " << (depth + 1)
                      << " | bestPairs=" << beam[0].true_pairs
                      << " | softScore=" << beam[0].soft_score
                      << " | beamSize=" << beam.size()
                      << " | layer=" << current_layer;
#ifdef _OPENMP
            std::cout << " | threads=" << omp_get_max_threads();
#endif
            std::cout << std::endl;
            
            // Kiểm tra điều kiện dừng
            if (beam[0].true_pairs >= max_pairs) {
                std::cout << "\n✅ Tìm thấy giải pháp hoàn chỉnh!\n";
                std::cout << "Tổng số bước: " << beam[0].path.size() << "\n";
                std::cout << "Số cặp: " << beam[0].true_pairs << "/" << max_pairs << "\n";
                return beam[0].path;
            }
        }
    }
    
    // Trả về kết quả tốt nhất nếu không tìm thấy giải pháp hoàn chỉnh
    if (!beam.empty()) {
        std::sort(beam.rbegin(), beam.rend());
        const BeamNode& best = beam[0];
        std::cout << "\n⚠️ Không đạt tối đa, nhưng đây là trạng thái tốt nhất:\n";
        std::cout << "Tổng số bước: " << best.path.size() << "\n";
        std::cout << "Cặp: " << best.true_pairs << "/" << max_pairs << "\n";
        return best.path;
    }
    
    std::cout << "\n❌ Không tìm thấy giải pháp\n";
    return {};
}

namespace rulebase_bfs_impl {

using Move = std::tuple<int, int, int>; // (size, row, col)
using Position = std::pair<int, int>;
using IntField = std::vector<std::vector<int>>;

int g_n = 0;

struct ScopedSizeSetter {
    int& ref;
    int previous;
    explicit ScopedSizeSetter(int& ref_, int new_value) : ref(ref_), previous(ref_) { ref = new_value; }
    ~ScopedSizeSetter() { ref = previous; }
};

struct BFSState {
    int dist = -1;
    std::vector<Move> path;
};

bool in_bounds(int x, int y) {
    return (0 <= x && x < g_n && 0 <= y && y < g_n);
}

std::vector<Position> spiral_coords(int size) {
    std::vector<Position> coords;
    int top = 0;
    int left = 0;
    int bottom = size - 1;
    int right = size - 1;

    while (top <= bottom && left <= right) {
        for (int j = left; j <= right; ++j) {
            coords.emplace_back(top, j);
        }
        ++top;
        if (top > bottom) break;

        for (int i = top; i <= bottom; ++i) {
            coords.emplace_back(i, right);
        }
        --right;
        if (left > right) break;

        for (int j = right; j >= left; --j) {
            coords.emplace_back(bottom, j);
        }
        --bottom;
        if (top > bottom) break;

        for (int i = bottom; i >= top; --i) {
            coords.emplace_back(i, left);
        }
        ++left;
    }

    return coords;
}

bool can_move(const Move& move, const std::vector<std::vector<bool>>& visited) {
    auto [size, top, left] = move;
    if (size <= 0) return false;

    for (int i = top; i < top + size; ++i) {
        for (int j = left; j < left + size; ++j) {
            if (!in_bounds(i, j) || visited[i][j]) {
                return false;
            }
        }
    }
    return true;
}

std::vector<Move> create_range_moves(const Move& base, int max_size) {
    std::vector<Move> result;
    auto [size, i, j] = base;
    (void)size;

    if (max_size < 2) {
        return result;
    }

    for (int top = 0; top < i + size; ++top) {
        for (int left = 0; left < j + size; ++left) {
            int lower = std::max({2, i - top + 1, j - left + 1});
            int upper = std::min({max_size, g_n - top + 1, g_n - left + 1});
            for (int move_size = lower; move_size < upper; ++move_size) {
                result.emplace_back(move_size, top, left);
            }
        }
    }

    return result;
}

void remove_position(std::vector<Position>& positions, const Position& pos) {
    auto it = std::find(positions.begin(), positions.end(), pos);
    if (it != positions.end()) {
        positions.erase(it);
    }
}

void rotate_field(IntField& field, const Move& move, std::map<int, std::vector<Position>>& pos_map) {
    auto [size, top, left] = move;
    std::vector<std::vector<int>> before(size, std::vector<int>(size));

    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            int r = top + row;
            int c = left + col;
            int value = field[r][c];
            before[row][col] = value;
            remove_position(pos_map[value], {r, c});
        }
    }

    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            int r = top + row;
            int c = left + col;
            int value = before[size - 1 - col][row];
            field[r][c] = value;
            pos_map[value].push_back({r, c});
        }
    }
}

std::vector<Move> rule_base_bfs_impl(IntField& field, int small_n, bool use_center_solver) {
    (void)use_center_solver;

    ScopedSizeSetter scoped_size(g_n, static_cast<int>(field.size()));
    std::vector<Move> move_list;
    if (g_n == 0) {
        return move_list;
    }

    std::map<int, std::vector<Position>> value_positions;
    for (int i = 0; i < g_n; ++i) {
        for (int j = 0; j < g_n; ++j) {
            value_positions[field[i][j]].push_back({i, j});
        }
    }

    std::vector<Position> order = spiral_coords(g_n);
    std::vector<std::vector<bool>> visited_spiral(g_n, std::vector<bool>(g_n, false));

    int limit = g_n * g_n - small_n * small_n;
    if (limit < 0) limit = 0;

    for (int k = 0; k < limit; k += 2) {
        const Position cell0 = order[k];
        const Position cell1 = order[k + 1];

        int value = field[cell0.first][cell0.second];
        auto& positions = value_positions[value];
        Position current = positions.front();
        if (current == cell0) {
            current = positions.back();
        }

        std::pair<int, int> rot_dir = {cell1.second - cell0.second, -(cell1.first - cell0.first)};
        visited_spiral[cell0.first][cell0.second] = true;

        std::vector<std::vector<BFSState>> visited_field(g_n, std::vector<BFSState>(g_n));
        visited_field[current.first][current.second].dist = 0;

        std::vector<Position> goals;
        goals.push_back(cell1);
        int neighbor_row = cell0.first + rot_dir.first;
        int neighbor_col = cell0.second + rot_dir.second;
        if (in_bounds(neighbor_row, neighbor_col) && !visited_spiral[neighbor_row][neighbor_col]) {
            goals.emplace_back(neighbor_row, neighbor_col);
        }

        std::queue<Position> q;
        q.push(current);

        while (!q.empty()) {
            Position cur = q.front();
            q.pop();

            bool all_reached = true;
            for (const Position& goal : goals) {
                if (visited_field[goal.first][goal.second].dist == -1) {
                    all_reached = false;
                    break;
                }
            }
            if (all_reached) {
                break;
            }

            const BFSState& state = visited_field[cur.first][cur.second];
            auto candidate_moves = create_range_moves(Move{1, cur.first, cur.second}, g_n - 1);
            for (const Move& move : candidate_moves) {
                auto [ms, mi, mj] = move;
                int next_row = mi + cur.second - mj;
                int next_col = mj + (ms - 1 - (cur.first - mi));

                if (!in_bounds(next_row, next_col)) continue;
                if (!can_move(move, visited_spiral)) continue;
                if (visited_spiral[next_row][next_col]) continue;

                BFSState& next_state = visited_field[next_row][next_col];
                int new_dist = state.dist + 1;
                std::vector<Move> new_path = state.path;
                new_path.push_back(move);

                if (next_state.dist == -1 || new_dist < next_state.dist ||
                    (new_dist == next_state.dist && new_path < next_state.path)) {
                    next_state.dist = new_dist;
                    next_state.path = std::move(new_path);
                    q.emplace(next_row, next_col);
                }
            }
        }

        Position neighbor = {neighbor_row, neighbor_col};
        for (const Position& goal : goals) {
            if (goal == neighbor) {
                BFSState& state = visited_field[goal.first][goal.second];
                if (state.dist != -1) {
                    Move extra_move{2, 0, 0};
                    if (rot_dir == std::make_pair(1, 0)) {
                        extra_move = Move{2, cell0.first, cell0.second};
                    } else if (rot_dir == std::make_pair(0, -1)) {
                        extra_move = Move{2, cell0.first + rot_dir.first, cell0.second + rot_dir.second};
                    } else if (rot_dir == std::make_pair(-1, 0)) {
                        extra_move = Move{2, cell1.first + rot_dir.first, cell1.second + rot_dir.second};
                    } else if (rot_dir == std::make_pair(0, 1)) {
                        extra_move = Move{2, cell1.first, cell1.second};
                    }
                    state.dist += 1;
                    state.path.push_back(extra_move);
                }
                break;
            }
        }

        BFSState best_state;
        for (const Position& goal : goals) {
            const BFSState& candidate = visited_field[goal.first][goal.second];
            if (candidate.dist == -1) continue;
            if (best_state.dist == -1 || candidate.dist < best_state.dist ||
                (candidate.dist == best_state.dist && candidate.path < best_state.path)) {
                best_state = candidate;
            }
        }

        for (const Move& move : best_state.path) {
            rotate_field(field, move, value_positions);
            move_list.push_back(move);
        }
    }

    return move_list;
}

} // namespace rulebase_bfs_impl

namespace rulebase_bfs_pair_impl {

using Move = std::tuple<int, int, int>;
using Position = std::pair<int, int>;
using IntField = std::vector<std::vector<int>>;

namespace distance_solver {

using PairField = std::vector<std::vector<std::pair<int, int>>>;
using PosMap = std::map<std::pair<int, int>, std::pair<int, int>>;

int gd_n = 0;

void movefield(PairField& field, const Move& move, PosMap& pos_map, bool right) {
    const auto [size, top, left] = move;

    if (right) {
        PosMap updated;
        for (int row = 0; row < size; ++row) {
            for (int col = 0; col < size; ++col) {
                const std::pair<int, int> source = {top + size - 1 - col, left + row};
                const std::pair<int, int> dest = {top + row, left + col};
                const auto [orig_row, orig_col] = pos_map[source];
                field[orig_row][orig_col] = dest;
                updated[dest] = {orig_row, orig_col};
            }
        }
        for (const auto& entry : updated) {
            pos_map[entry.first] = entry.second;
        }
        return;
    }

    std::vector<std::vector<std::pair<int, int>>> before(size, std::vector<std::pair<int, int>>(size));
    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            before[row][col] = field[top + row][left + col];
        }
    }
    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            field[top + row][left + col] = before[col][size - row - 1];
            pos_map[before[col][size - row - 1]] = {top + row, left + col};
        }
    }
}

std::pair<int, int> check(const IntField& original,
                          const PairField& field,
                          const Move& move = Move{-1, -1, -1},
                          const PosMap* pos_map = nullptr,
                          const std::map<int, std::vector<std::pair<int, int>>>* num_pairs = nullptr,
                          bool right = true) {
    int cnt = 0;
    int fitness = 0;
    if (num_pairs == nullptr) {
        std::map<int, std::pair<int, int>> pos_lookup;
        for (int i = 0; i < gd_n; ++i) {
            for (int j = 0; j < gd_n; ++j) {
                const auto [ii, jj] = field[i][j];
                int value = original[i][j];
                const auto it = pos_lookup.find(value);
                if (it != pos_lookup.end()) {
                    int dist = std::abs(it->second.first - ii) + std::abs(it->second.second - jj);
                    cnt += (dist == 1);
                    fitness += dist * dist;
                } else {
                    pos_lookup[value] = {ii, jj};
                }
            }
        }
        return {cnt, -fitness};
    }

    const auto [size, top, left] = move;
    std::set<int> seen;

    for (int ii = top; ii < top + size; ++ii) {
        for (int jj = left; jj < left + size; ++jj) {
            int orig_i = ii;
            int orig_j = jj;
            if (right) {
                std::tie(orig_i, orig_j) = pos_map->at({ii, jj});
            }
            int value = original[orig_i][orig_j];
            if (!seen.insert(value).second) {
                continue;
            }
            const auto& pair_list = num_pairs->at(value);
            const auto pos0 = field[pair_list[0].first][pair_list[0].second];
            const auto pos1 = field[pair_list[1].first][pair_list[1].second];
            int dist = std::abs(pos0.first - pos1.first) + std::abs(pos0.second - pos1.second);
            cnt += (dist == 1);
            fitness += dist * dist;
        }
    }

    return {cnt, -fitness};
}

std::tuple<std::tuple<int, int, int>, Move, bool> dfs(const IntField& original,
                                                      PairField& field,
                                                      PosMap& pos_map,
                                                      const std::map<int, std::vector<std::pair<int, int>>>& num_pairs,
                                                      int deep,
                                                      std::pair<int, int> fitness_pair,
                                                      const std::vector<Move>& size_i_j) {
    if (deep == 0) {
        return {std::make_tuple(-1, 0, 0), Move{0, 0, 0}, true};
    }

    std::vector<std::tuple<std::tuple<int, int, int>, Move, bool>> move_list;
    move_list.reserve(size_i_j.size() * 2);

    for (const Move& move : size_i_j) {
        for (bool dir_right : {true, false}) {
            auto fp = fitness_pair;
            const auto before = check(original, field, move, &pos_map, &num_pairs, dir_right);
            fp.first -= before.first;
            fp.second -= before.second;

            movefield(field, move, pos_map, dir_right);

            const auto after = check(original, field, move, &pos_map, &num_pairs, dir_right);
            fp.first += after.first;
            fp.second += after.second;

            const auto fp0 = std::make_tuple(fp.first, fp.second, deep);
            auto dfs_result = dfs(original, field, pos_map, num_pairs, deep - 1, fp, size_i_j);
            const auto& fp1_tuple = std::get<0>(dfs_result);
            const auto fp1 = std::make_tuple(std::get<0>(fp1_tuple), std::get<1>(fp1_tuple), deep - 1);

            move_list.emplace_back(std::max(fp0, fp1), move, dir_right);

            for (int i = 0; i < 3; ++i) {
                movefield(field, move, pos_map, dir_right);
            }
        }
    }

    if (move_list.empty()) {
        return {std::make_tuple(-1, 0, 0), Move{0, 0, 0}, true};
    }

    return *std::max_element(move_list.begin(), move_list.end());
}

std::vector<Move> distance_greedy(const IntField& original) {
    gd_n = static_cast<int>(original.size());
    if (gd_n <= 1) {
        return {};
    }

    std::vector<Move> size_i_j;
    for (int size = 2; size < gd_n; ++size) {
        for (int i = 0; i <= gd_n - size; ++i) {
            for (int j = 0; j <= gd_n - size; ++j) {
                size_i_j.emplace_back(size, i, j);
            }
        }
    }

    if (size_i_j.empty()) {
        return {};
    }

    PairField field(gd_n, std::vector<std::pair<int, int>>(gd_n));
    PosMap pos_map;
    for (int i = 0; i < gd_n; ++i) {
        for (int j = 0; j < gd_n; ++j) {
            field[i][j] = {i, j};
            pos_map[{i, j}] = {i, j};
        }
    }

    std::map<int, std::vector<std::pair<int, int>>> num_pairs;
    for (int i = 0; i < gd_n; ++i) {
        for (int j = 0; j < gd_n; ++j) {
            num_pairs[original[i][j]].push_back({i, j});
        }
    }

    std::deque<Move> move_deque;
    const auto fitness_pair = check(original, field);
    std::tuple<int, int, int> max_check = {fitness_pair.first, fitness_pair.second, 0};
    constexpr int deep = 2;
    int t = gd_n * gd_n;
    std::vector<Move> best_sequence;

    while (t--) {
        const auto current = check(original, field);
        if (current.first >= gd_n * gd_n / 2) {
            return std::vector<Move>(move_deque.begin(), move_deque.end());
        }

        const auto [score_tuple, move, dir_right] = dfs(original, field, pos_map, num_pairs, deep, current, size_i_j);
        movefield(field, move, pos_map, dir_right);

        if (dir_right) {
            move_deque.push_back(move);
        } else {
            move_deque.push_front(move);
        }

        const auto candidate = std::make_tuple(std::get<0>(score_tuple),
                                               std::get<1>(score_tuple),
                                               std::get<2>(score_tuple));
        if (candidate > max_check) {
            max_check = candidate;
            best_sequence.assign(move_deque.begin(), move_deque.end());
        }
    }

    if (!best_sequence.empty()) {
        return best_sequence;
    }
    return std::vector<Move>(move_deque.begin(), move_deque.end());
}

} // namespace distance_solver

int g_n = 0;

struct BFSState {
    int dist = -1;
    std::vector<Move> path;
};

bool can_move(const Move& move,
              const std::vector<std::vector<bool>>& visited,
              const std::vector<Position>& willmove_positions = {}) {
    const auto [size, top, left] = move;
    int willmove_count = 0;

    for (int i = top; i < top + size; ++i) {
        for (int j = left; j < left + size; ++j) {
            if (i < 0 || j < 0 || i >= g_n || j >= g_n) {
                return false;
            }
            if (visited[i][j]) {
                return false;
            }
            if (std::find(willmove_positions.begin(), willmove_positions.end(), Position{i, j}) !=
                willmove_positions.end()) {
                ++willmove_count;
            }
        }
    }

    if (!willmove_positions.empty() && willmove_count < static_cast<int>(willmove_positions.size())) {
        return false;
    }

    return true;
}

void rotate_field_simple(IntField& field, const Move& move) {
    const auto [size, top, left] = move;
    std::vector<std::vector<int>> before(size, std::vector<int>(size));
    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            before[row][col] = field[top + row][left + col];
        }
    }
    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            field[top + row][left + col] = before[size - 1 - col][row];
        }
    }
}

std::vector<std::vector<Position>> around_coords_evolve(int n) {
    std::vector<std::vector<Position>> layers;
    for (int k = 0; k < n; k += 2) {
        std::vector<Position> layer;

        // Top edge left -> right
        for (int j = k; j < n - k; j += 2) {
            if (k + 1 < n - k) {
                layer.emplace_back(k, j);
                if (j + 1 < n - k) {
                    layer.emplace_back(k, j + 1);
                }
            }
        }

        // Right edge top -> bottom
        for (int i = k + 2; i < n - k; i += 2) {
            if (i + 1 < n - k) {
                layer.emplace_back(i, n - k - 1);
                layer.emplace_back(i + 1, n - k - 1);
            }
        }

        // Bottom edge right -> left
        for (int j = n - k - 3; j >= k; j -= 2) {
            if (n - k - 1 >= k + 1) {
                layer.emplace_back(n - k - 1, j + 1);
                layer.emplace_back(n - k - 1, j);
            }
        }

        // Left edge bottom -> top
        for (int i = n - k - 3; i >= k + 2; i -= 2) {
            if (i + 1 <= n - k - 1) {
                layer.emplace_back(i + 1, k);
                layer.emplace_back(i, k);
            }
        }

        layers.push_back(std::move(layer));
    }
    return layers;
}

std::set<Move> create_range_moves_from_positions(const std::vector<Position>& positions, int max_size = -1) {
    if (max_size < 0) {
        max_size = g_n - 1;
    }

    std::set<Move> moves;
    for (const auto& pos : positions) {
        const int i = pos.first;
        const int j = pos.second;
        for (int ii = 0; ii <= i; ++ii) {
            for (int jj = 0; jj <= j; ++jj) {
                int lower = std::max({2, i - ii + 1, j - jj + 1});
                int upper = std::min({max_size + 1, g_n - ii + 1, g_n - jj + 1});
                for (int size = lower; size < upper; ++size) {
                    moves.emplace(size, ii, jj);
                }
            }
        }
    }
    return moves;
}

using PairState = std::vector<std::array<Position, 2>>;

// Cấu trúc cho beam search xây viền
struct BorderBeamNode {
    IntField field;
    std::vector<Move> path;
    size_t matched_pairs;  // Số cặp đã đúng vị trí trong target config
    size_t total_distance; // Tổng khoảng cách đến target
    
    bool operator<(const BorderBeamNode& other) const {
        if (matched_pairs != other.matched_pairs) {
            return matched_pairs < other.matched_pairs;
        }
        return total_distance > other.total_distance; // Ưu tiên distance nhỏ hơn
    }
};

// Tính số cặp đã đúng vị trí và tổng khoảng cách đến target
std::pair<size_t, size_t> evaluate_border_progress(
    const IntField& field,
    const std::vector<std::array<Position, 2>>& target_pairs) {
    size_t matched = 0;
    size_t total_dist = 0;
    
    for (const auto& target_pair : target_pairs) {
        const Position& target_pos0 = target_pair[0];
        const Position& target_pos1 = target_pair[1];
        
        if (target_pos0.first < 0 || target_pos0.first >= g_n || 
            target_pos0.second < 0 || target_pos0.second >= g_n ||
            target_pos1.first < 0 || target_pos1.first >= g_n || 
            target_pos1.second < 0 || target_pos1.second >= g_n) {
            continue;
        }
        
        // Kiểm tra xem ở vị trí target đã có cặp đúng chưa
        int value0 = field[target_pos0.first][target_pos0.second];
        int value1 = field[target_pos1.first][target_pos1.second];
        
        // Kiểm tra xem 2 vị trí target có kề nhau không
        int manhattan = std::abs(target_pos0.first - target_pos1.first) + 
                       std::abs(target_pos0.second - target_pos1.second);
        
        if (manhattan == 1 && value0 == value1) {
            // Đã có cặp đúng ở vị trí target
            matched++;
        } else {
            // Tính khoảng cách: tìm entity giống value0 và value1 gần target nhất
            int min_dist0 = std::numeric_limits<int>::max();
            int min_dist1 = std::numeric_limits<int>::max();
            
            for (int i = 0; i < g_n; ++i) {
                for (int j = 0; j < g_n; ++j) {
                    if (field[i][j] == value0) {
                        int dist = std::abs(i - target_pos0.first) + std::abs(j - target_pos0.second);
                        min_dist0 = std::min(min_dist0, dist);
                    }
                    if (field[i][j] == value1) {
                        int dist = std::abs(i - target_pos1.first) + std::abs(j - target_pos1.second);
                        min_dist1 = std::min(min_dist1, dist);
                    }
                }
            }
            
            // Nếu value0 == value1, cần tìm 2 entity gần nhất
            if (value0 == value1) {
                std::vector<Position> positions;
                for (int i = 0; i < g_n; ++i) {
                    for (int j = 0; j < g_n; ++j) {
                        if (field[i][j] == value0) {
                            positions.push_back({i, j});
                        }
                    }
                }
                
                if (positions.size() >= 2) {
                    int min_pair_dist = std::numeric_limits<int>::max();
                    for (size_t i = 0; i < positions.size(); ++i) {
                        for (size_t j = i + 1; j < positions.size(); ++j) {
                            int dist1 = std::abs(positions[i].first - target_pos0.first) + 
                                       std::abs(positions[i].second - target_pos0.second);
                            int dist2 = std::abs(positions[j].first - target_pos1.first) + 
                                       std::abs(positions[j].second - target_pos1.second);
                            int dist_alt = std::abs(positions[i].first - target_pos1.first) + 
                                          std::abs(positions[i].second - target_pos1.second) +
                                          std::abs(positions[j].first - target_pos0.first) + 
                                          std::abs(positions[j].second - target_pos0.second);
                            min_pair_dist = std::min(min_pair_dist, std::min(dist1 + dist2, dist_alt));
                        }
                    }
                    total_dist += min_pair_dist;
                }
            } else {
                total_dist += min_dist0 + min_dist1;
            }
        }
    }
    
    return {matched, total_dist};
}

// Beam search để xây viền không khóa vị trí
std::vector<Move> beam_search_border(
    const IntField& field,
    const std::vector<std::array<Position, 2>>& target_pairs,
    size_t beam_width = 200,
    size_t max_depth = 20,
    std::chrono::milliseconds timeout = std::chrono::milliseconds(3000)) {
    
    if (target_pairs.empty()) {
        return {};
    }
    
    auto start_time = std::chrono::steady_clock::now();
    
    // Sinh tất cả moves có thể (không giới hạn bởi visited)
    std::vector<Move> all_moves;
    for (int size = 2; size < g_n; ++size) {
        for (int i = 0; i + size <= g_n; ++i) {
            for (int j = 0; j + size <= g_n; ++j) {
                all_moves.emplace_back(size, i, j);
            }
        }
    }
    
    if (all_moves.empty()) {
        return {};
    }
    
    // Khởi tạo beam
    std::vector<BorderBeamNode> beam;
    IntField start_field = field;
    auto [matched, dist] = evaluate_border_progress(start_field, target_pairs);
    beam.push_back({start_field, {}, matched, dist});
    
    // Kiểm tra xem đã đạt target chưa
    if (matched == target_pairs.size()) {
        return {};
    }
    
    std::unordered_set<uint64_t> seen;
    
    for (size_t depth = 0; depth < max_depth; ++depth) {
        // Kiểm tra timeout
        auto elapsed = std::chrono::steady_clock::now() - start_time;
        if (std::chrono::duration_cast<std::chrono::milliseconds>(elapsed) >= timeout) {
            break;
        }
        
        std::vector<BorderBeamNode> candidates;
        candidates.reserve(beam.size() * all_moves.size() / 10);
        
        for (const auto& node : beam) {
            for (const Move& move : all_moves) {
                IntField new_field = node.field;
                rotate_field_simple(new_field, move);
                
                // Tính hash đơn giản để tránh duplicate
                uint64_t hash = 0;
                for (int i = 0; i < g_n; ++i) {
                    for (int j = 0; j < g_n; ++j) {
                        hash = hash * 31 + new_field[i][j];
                    }
                }
                
                if (seen.count(hash)) continue;
                seen.insert(hash);
                
                auto [new_matched, new_dist] = evaluate_border_progress(new_field, target_pairs);
                
                std::vector<Move> new_path = node.path;
                new_path.push_back(move);
                
                candidates.push_back({new_field, new_path, new_matched, new_dist});
                
                // Nếu đạt target, trả về ngay
                if (new_matched == target_pairs.size()) {
                    return new_path;
                }
            }
        }
        
        if (candidates.empty()) break;
        
        // Sắp xếp và chọn beam tốt nhất
        std::sort(candidates.rbegin(), candidates.rend());
        
        beam.clear();
        seen.clear();
        size_t take = std::min(beam_width, candidates.size());
        for (size_t i = 0; i < take; ++i) {
            uint64_t hash = 0;
            for (int r = 0; r < g_n; ++r) {
                for (int c = 0; c < g_n; ++c) {
                    hash = hash * 31 + candidates[i].field[r][c];
                }
            }
            seen.insert(hash);
            beam.push_back(candidates[i]);
        }
    }
    
    // Trả về path tốt nhất nếu tìm thấy
    if (!beam.empty()) {
        std::sort(beam.rbegin(), beam.rend());
        return beam[0].path;
    }
    
    return {};
}

std::vector<Move> bfs_pair_evolve(const IntField& field,
                                  const PairState& target_pairs,
                                  const std::vector<std::vector<bool>>& visited,
                                  int max_depth = -1,
                                  std::chrono::milliseconds timeout = std::chrono::milliseconds(0)) {
    if (target_pairs.empty()) {
        return {};
    }

    auto start_time = std::chrono::steady_clock::now();
    std::map<PairState, BFSState> state_info;
    std::deque<PairState> queue;

    PairState start_state = target_pairs;
    state_info[start_state] = {0, {}};
    queue.push_back(start_state);

    size_t nodes_processed = 0;
    const size_t check_interval = 100; // Kiểm tra timeout mỗi 100 nodes (thường xuyên hơn)
    const size_t max_nodes = 50000; // Giới hạn số nodes để tránh BFS quá lớn

    while (!queue.empty()) {
        // Giới hạn số nodes để tránh memory overflow
        if (nodes_processed > max_nodes) {
            return {}; // Quá nhiều nodes, trả về rỗng để fallback
        }
        // Kiểm tra timeout thường xuyên hơn
        if (timeout.count() > 0) {
            nodes_processed++;
            if (nodes_processed % check_interval == 0) {
                auto elapsed = std::chrono::steady_clock::now() - start_time;
                if (std::chrono::duration_cast<std::chrono::milliseconds>(elapsed) >= timeout) {
                    return {}; // Timeout, trả về rỗng để fallback
                }
            }
        }
        
        // Kiểm tra timeout trước mỗi node để tránh xử lý quá lâu
        if (timeout.count() > 0 && nodes_processed % 10 == 0) {
            auto elapsed = std::chrono::steady_clock::now() - start_time;
            if (std::chrono::duration_cast<std::chrono::milliseconds>(elapsed) >= timeout) {
                return {}; // Timeout
            }
        }

        PairState current = queue.front();
        queue.pop_front();
        const BFSState& current_info = state_info[current];

        // Kiểm tra max_depth
        if (max_depth > 0 && current_info.dist >= max_depth) {
            continue;
        }

        bool goal_reached = true;
        for (const auto& pair : current) {
            const Position& a = pair[0];
            const Position& b = pair[1];
            if (a.first < 0 || a.first >= g_n || a.second < 0 || a.second >= g_n ||
                b.first < 0 || b.first >= g_n || b.second < 0 || b.second >= g_n ||
                field[a.first][a.second] != field[b.first][b.second]) {
                goal_reached = false;
                break;
            }
        }

        if (goal_reached) {
            std::vector<Move> path = current_info.path;
            std::reverse(path.begin(), path.end());
            return path;
        }

        std::vector<Position> flat_positions;
        flat_positions.reserve(current.size() * 2);
        for (const auto& pair : current) {
            flat_positions.push_back(pair[0]);
            flat_positions.push_back(pair[1]);
        }

        const auto candidate_moves = create_range_moves_from_positions(flat_positions);
        for (const auto& move : candidate_moves) {
            if (!can_move(move, visited)) {
                continue;
            }

            const auto [size, top, left] = move;
            PairState next_state = current;
            bool affected = false;

            for (auto& pair : next_state) {
                for (auto& pos : pair) {
                    if (pos.first >= top && pos.first <= top + size - 1 &&
                        pos.second >= left && pos.second <= left + size - 1) {
                        const int rel_row = pos.first - top;
                        const int rel_col = pos.second - left;
                        pos.first = top + size - 1 - rel_col;
                        pos.second = left + rel_row;
                        affected = true;
                    }
                }
            }

            if (!affected) {
                continue;
            }

            auto it = state_info.find(next_state);
            if (it == state_info.end() || current_info.dist + 1 < it->second.dist) {
                BFSState next_info;
                next_info.dist = current_info.dist + 1;
                next_info.path = current_info.path;
                next_info.path.push_back(move);
                state_info[next_state] = next_info;
                queue.push_back(next_state);
            }
        }
    }

    return {};
}

// Phiên bản mới dùng beam search, không khóa vị trí
std::vector<Move> rule_base_beam_border_impl(IntField field, int small_n, bool finish_inner) {
    g_n = static_cast<int>(field.size());
    std::vector<Move> move_list;
    if (g_n == 0) {
        return move_list;
    }
    if (g_n < 2) {
        small_n = 0;
        return move_list;
    }

    small_n = std::max(2, std::min(g_n, small_n));
    const auto around_list = around_coords_evolve(g_n);
    const int iterations = g_n / 2 - small_n / 2;

    for (int layer = 0; layer < iterations && layer < static_cast<int>(around_list.size()); ++layer) {
        const auto& layer_positions = around_list[layer];
        if (layer_positions.empty()) continue;

        // Build target configuration cho layer này
        std::vector<std::array<Position, 2>> target_pairs;
        for (int idx = 0; idx < static_cast<int>(layer_positions.size()); idx += 2) {
            if (idx + 1 < static_cast<int>(layer_positions.size())) {
                target_pairs.push_back({layer_positions[idx], layer_positions[idx + 1]});
            }
        }

        if (target_pairs.empty()) continue;

        // Dùng beam search để đạt target configuration
        // Xử lý từng nhóm 2 cặp để giảm complexity
        for (size_t pair_idx = 0; pair_idx < target_pairs.size(); pair_idx += 2) {
            std::vector<std::array<Position, 2>> current_targets;
            current_targets.push_back(target_pairs[pair_idx]);
            if (pair_idx + 1 < target_pairs.size()) {
                current_targets.push_back(target_pairs[pair_idx + 1]);
            }

            // Beam search với timeout và depth limit
            size_t beam_width = (g_n > 16) ? 150 : 250;
            size_t max_depth = (g_n > 16) ? 15 : 20;
            auto timeout = (g_n > 16) ? std::chrono::milliseconds(2000) : std::chrono::milliseconds(3000);
            
            auto beam_moves = beam_search_border(field, current_targets, beam_width, max_depth, timeout);

            // Áp dụng moves
            for (const auto& mv : beam_moves) {
                rotate_field_simple(field, mv);
                move_list.push_back(mv);
            }
        }
    }

    // Xử lý phần center nhỏ (giống như bản cũ)
    if (small_n == 2 && g_n >= 3 && finish_inner) {
        if (field[g_n - 2][0] != field[g_n - 2][1] && field[g_n - 2][0] != field[g_n - 1][0]) {
            const std::array<Move, 2> adjustments{Move{2, g_n - 3, 0}, Move{3, g_n - 3, 1}};
            for (const auto& mv : adjustments) {
                rotate_field_simple(field, mv);
                move_list.push_back(mv);
            }
        }
    }

    small_n = std::max(0, std::min(g_n, small_n));
    if (finish_inner && small_n > 0) {
        const int start_i = g_n - small_n;
        const int start_j = 0;

        IntField small_field(small_n, std::vector<int>(small_n, 0));
        for (int i = 0; i < small_n; ++i) {
            for (int j = 0; j < small_n; ++j) {
                small_field[i][j] = field[start_i + i][start_j + j];
            }
        }

        std::vector<Move> small_moves = distance_solver::distance_greedy(small_field);
        for (const auto& sm : small_moves) {
            Move global_move{std::get<0>(sm), start_i + std::get<1>(sm), start_j + std::get<2>(sm)};
            rotate_field_simple(field, global_move);
            move_list.push_back(global_move);
        }
    }

    return move_list;
}

std::vector<Move> rule_base_bfs_pair_impl(IntField field, int small_n, bool finish_inner) {
    g_n = static_cast<int>(field.size());
    std::vector<Move> move_list;
    if (g_n == 0) {
        return move_list;
    }
    if (g_n < 2) {
        small_n = 0;
        return move_list;
    }

    small_n = std::max(2, std::min(g_n, small_n));
    const auto around_list = around_coords_evolve(g_n);
    std::vector<std::vector<bool>> visited(g_n, std::vector<bool>(g_n, false));
    const int iterations = g_n / 2 - small_n / 2;
    const int turn_threshold = 8;

    for (int layer = 0; layer < iterations && layer < static_cast<int>(around_list.size()); ++layer) {
        const auto& layer_positions = around_list[layer];
        if (layer_positions.empty()) continue;

        Position up_reverse_anchor{-1, -1};
        std::map<Position, Position> up_reverse_map;
        bool up_reverse_active = true;

        Position right_reverse_anchor{-1, -1};
        std::map<Position, Position> right_reverse_map;

        for (int idx = 0; idx < static_cast<int>(layer_positions.size()); idx += 4) {
            const Position original0 = layer_positions[idx];
            const Position original1 = layer_positions[idx + 1];
            Position original2 = original0;
            Position original3 = original1;
            if (idx + 2 < static_cast<int>(layer_positions.size())) {
                original2 = layer_positions[idx + 2];
            }
            if (idx + 3 < static_cast<int>(layer_positions.size())) {
                original3 = layer_positions[idx + 3];
            }

            Position pos0 = original0;
            Position pos1 = original1;
            Position pos2 = original2;
            Position pos3 = original3;

            if (pos0.first > layer * 2 + 1 && up_reverse_active && up_reverse_anchor.first != -1) {
                up_reverse_active = false;
                std::set<Position> reset_positions;
                for (const auto& entry : up_reverse_map) {
                    visited[entry.first.first][entry.first.second] = false;
                    reset_positions.insert(entry.second);
                }
                for (const auto& entry : reset_positions) {
                    visited[entry.first][entry.second] = true;
                }
                up_reverse_map.clear();

                Move rotation{(g_n - layer * 2) - up_reverse_anchor.second,
                              up_reverse_anchor.first,
                              up_reverse_anchor.second};
                rotate_field_simple(field, rotation);
                move_list.push_back(rotation);
            } else if ((g_n - layer * 2 >= turn_threshold) &&
                       pos0.second == (g_n - layer * 2) / 2 - ((g_n - layer * 2) / 2 % 2) &&
                       up_reverse_anchor.first == -1) {
                up_reverse_anchor = pos0;
            }

            if ((g_n - layer * 2 >= turn_threshold) &&
                pos0.first == (g_n - layer * 2) / 2 - ((g_n - layer * 2) / 2 % 2) + layer * 2 &&
                right_reverse_anchor.first == -1) {
                right_reverse_anchor = pos0;
            }

            if (up_reverse_anchor.first != -1 && up_reverse_active) {
                Position transformed0{
                    up_reverse_anchor.first + (pos0.second - up_reverse_anchor.second),
                    up_reverse_anchor.second + (pos0.first - up_reverse_anchor.first)};
                Position transformed1{
                    up_reverse_anchor.first + (pos1.second - up_reverse_anchor.second),
                    up_reverse_anchor.second + (pos1.first - up_reverse_anchor.first)};
                up_reverse_map[transformed0] = original0;
                up_reverse_map[transformed1] = original1;
                pos0 = transformed0;
                pos1 = transformed1;
            }

            if (right_reverse_anchor.first != -1) {
                Position transformed0{
                    right_reverse_anchor.first + (right_reverse_anchor.second - pos0.second),
                    right_reverse_anchor.second - (pos0.first - right_reverse_anchor.first)};
                Position transformed1{
                    right_reverse_anchor.first + (right_reverse_anchor.second - pos1.second),
                    right_reverse_anchor.second - (pos1.first - right_reverse_anchor.first)};
                right_reverse_map[transformed0] = original0;
                right_reverse_map[transformed1] = original1;
                pos0 = transformed0;
                pos1 = transformed1;
                if (idx + 2 < static_cast<int>(layer_positions.size())) {
                    Position transformed2{
                        right_reverse_anchor.first + (right_reverse_anchor.second - pos2.second),
                        right_reverse_anchor.second - (pos2.first - right_reverse_anchor.first)};
                    right_reverse_map[transformed2] = original2;
                    pos2 = transformed2;
                }
                if (idx + 3 < static_cast<int>(layer_positions.size())) {
                    Position transformed3{
                        right_reverse_anchor.first + (right_reverse_anchor.second - pos3.second),
                        right_reverse_anchor.second - (pos3.first - right_reverse_anchor.first)};
                    right_reverse_map[transformed3] = original3;
                    pos3 = transformed3;
                }
            }

            std::vector<std::array<Position, 2>> goal_pairs;
            goal_pairs.reserve(2);
            goal_pairs.push_back({pos0, pos1});
            bool has_two_pairs = (idx + 2 < static_cast<int>(layer_positions.size()));
            if (has_two_pairs) {
                goal_pairs.push_back({pos2, pos3});
            }

            // Thử xử lý 2 cặp với timeout và depth limit
            std::vector<Move> bfs_moves;
            bool used_fallback = false;
            
            if (has_two_pairs) {
                // Timeout: 3 giây cho 2 cặp, max_depth: 15 bước (tăng để tránh timeout quá sớm)
                bfs_moves = bfs_pair_evolve(field, goal_pairs, visited, 15, 
                                          std::chrono::milliseconds(3000));
                
                // Nếu timeout hoặc không tìm thấy, fallback về xử lý từng cặp
                if (bfs_moves.empty()) {
                    // Debug: có thể là timeout hoặc không tìm thấy solution
                    used_fallback = true;
                    // Xử lý cặp đầu tiên
                    std::vector<std::array<Position, 2>> single_pair1 = {{pos0, pos1}};
                    bfs_moves = bfs_pair_evolve(field, single_pair1, visited, 20, 
                                              std::chrono::milliseconds(5000));
                    
                    // Áp dụng moves và cập nhật visited cho cặp đầu
                    if (!bfs_moves.empty()) {
                        for (const auto& mv : bfs_moves) {
                            rotate_field_simple(field, mv);
                            move_list.push_back(mv);
                        }
                        if (pos0.first >= 0 && pos0.first < g_n && pos0.second >= 0 && pos0.second < g_n) {
                            visited[pos0.first][pos0.second] = true;
                        }
                        if (pos1.first >= 0 && pos1.first < g_n && pos1.second >= 0 && pos1.second < g_n) {
                            visited[pos1.first][pos1.second] = true;
                        }
                        
                        // Xử lý cặp thứ hai
                        std::vector<std::array<Position, 2>> single_pair2 = {{pos2, pos3}};
                        auto bfs_moves2 = bfs_pair_evolve(field, single_pair2, visited, 20, 
                                                         std::chrono::milliseconds(5000));
                        for (const auto& mv : bfs_moves2) {
                            rotate_field_simple(field, mv);
                            move_list.push_back(mv);
                        }
                        if (pos2.first >= 0 && pos2.first < g_n && pos2.second >= 0 && pos2.second < g_n) {
                            visited[pos2.first][pos2.second] = true;
                        }
                        if (pos3.first >= 0 && pos3.first < g_n && pos3.second >= 0 && pos3.second < g_n) {
                            visited[pos3.first][pos3.second] = true;
                        }
                    }
                }
            } else {
                // Chỉ có 1 cặp, xử lý bình thường với timeout dài hơn
                bfs_moves = bfs_pair_evolve(field, goal_pairs, visited, 20, 
                                          std::chrono::milliseconds(5000));
            }

            // Chỉ xử lý moves và visited nếu không dùng fallback (vì fallback đã xử lý rồi)
            if (!used_fallback) {
                for (const auto& mv : bfs_moves) {
                    rotate_field_simple(field, mv);
                    move_list.push_back(mv);
                }
                
                // Cập nhật visited
                if (pos0.first >= 0 && pos0.first < g_n && pos0.second >= 0 && pos0.second < g_n) {
                    visited[pos0.first][pos0.second] = true;
                }
                if (pos1.first >= 0 && pos1.first < g_n && pos1.second >= 0 && pos1.second < g_n) {
                    visited[pos1.first][pos1.second] = true;
                }
                if (has_two_pairs) {
                    if (idx + 2 < static_cast<int>(layer_positions.size()) &&
                        pos2.first >= 0 && pos2.first < g_n && pos2.second >= 0 && pos2.second < g_n) {
                        visited[pos2.first][pos2.second] = true;
                    }
                    if (idx + 3 < static_cast<int>(layer_positions.size()) &&
                        pos3.first >= 0 && pos3.first < g_n && pos3.second >= 0 && pos3.second < g_n) {
                        visited[pos3.first][pos3.second] = true;
                    }
                }
            }

            if (right_reverse_anchor.first != -1 &&
                (idx + 4 >= static_cast<int>(layer_positions.size()))) {
                std::set<Position> reset_positions;
                for (const auto& entry : right_reverse_map) {
                    visited[entry.first.first][entry.first.second] = false;
                    reset_positions.insert(entry.second);
                }
                for (const auto& entry : reset_positions) {
                    visited[entry.first][entry.second] = true;
                }
                right_reverse_map.clear();

                Move rotation{g_n - right_reverse_anchor.first,
                              right_reverse_anchor.first,
                              right_reverse_anchor.second - (g_n - right_reverse_anchor.first) + 1};
                rotate_field_simple(field, rotation);
                move_list.push_back(rotation);
            }
        }
    }

    if (small_n == 2 && g_n >= 3 && finish_inner) {
        if (field[g_n - 2][0] != field[g_n - 2][1] && field[g_n - 2][0] != field[g_n - 1][0]) {
            const std::array<Move, 2> adjustments{Move{2, g_n - 3, 0}, Move{3, g_n - 3, 1}};
            for (const auto& mv : adjustments) {
                rotate_field_simple(field, mv);
                move_list.push_back(mv);
            }
        }
    }

    small_n = std::max(0, std::min(g_n, small_n));
    if (finish_inner && small_n > 0) {
        const int start_i = g_n - small_n;
        const int start_j = 0;

        IntField small_field(small_n, std::vector<int>(small_n, 0));
        for (int i = 0; i < small_n; ++i) {
            for (int j = 0; j < small_n; ++j) {
                small_field[i][j] = field[start_i + i][start_j + j];
            }
        }

        std::vector<Move> small_moves = distance_solver::distance_greedy(small_field);
        for (const auto& sm : small_moves) {
            Move global_move{std::get<0>(sm), start_i + std::get<1>(sm), start_j + std::get<2>(sm)};
            rotate_field_simple(field, global_move);
            move_list.push_back(global_move);
        }
    }

    return move_list;
}

} // namespace rulebase_bfs_pair_impl

std::vector<Enn> solve_rule_base(Field& field, size_t small_n, bool use_center_solver) {
    if (field.size() == 0) {
        return {};
    }

    if (small_n > field.size()) {
        small_n = field.size();
    }

    rulebase_bfs_impl::IntField int_field(field.size(), std::vector<int>(field.size()));
    for (size_t y = 0; y < field.size(); ++y) {
        for (size_t x = 0; x < field.size(); ++x) {
            int_field[y][x] = static_cast<int>(field(x, y).id);
        }
    }

    std::vector<std::tuple<int, int, int>> moves =
        rulebase_bfs_pair_impl::rule_base_bfs_pair_impl(int_field, static_cast<int>(small_n), use_center_solver);

    if (moves.empty()) {
        moves = rulebase_bfs_impl::rule_base_bfs_impl(
            int_field,
            static_cast<int>(small_n),
            use_center_solver);
    }

    std::vector<Enn> operations;
    operations.reserve(moves.size());

    for (const auto& move : moves) {
        int size, row, col;
        std::tie(size, row, col) = move;
        if (size < 2) continue;

        size_t s = static_cast<size_t>(size);
        size_t r = static_cast<size_t>(row);
        size_t c = static_cast<size_t>(col);

        if (r + s > field.size() || c + s > field.size()) {
            continue;
        }

        Enn enn = Enn::new_enn(c, r, s);
        field.guide(enn);
        operations.push_back(enn);
    }

    return operations;
}

std::vector<Enn> solve_rule_base_beam(Field& field, size_t small_n, bool use_center_solver) {
    if (field.size() == 0) {
        return {};
    }

    if (small_n > field.size()) {
        small_n = field.size();
    }

    rulebase_bfs_pair_impl::IntField int_field(field.size(), std::vector<int>(field.size()));
    for (size_t y = 0; y < field.size(); ++y) {
        for (size_t x = 0; x < field.size(); ++x) {
            int_field[y][x] = static_cast<int>(field(x, y).id);
        }
    }

    std::vector<std::tuple<int, int, int>> moves =
        rulebase_bfs_pair_impl::rule_base_beam_border_impl(int_field, static_cast<int>(small_n), use_center_solver);

    std::vector<Enn> operations;
    operations.reserve(moves.size());

    for (const auto& move : moves) {
        int size, row, col;
        std::tie(size, row, col) = move;
        if (size < 2) continue;

        size_t s = static_cast<size_t>(size);
        size_t r = static_cast<size_t>(row);
        size_t c = static_cast<size_t>(col);

        if (r + s > field.size() || c + s > field.size()) {
            continue;
        }

        Enn enn = Enn::new_enn(c, r, s);
        field.guide(enn);
        operations.push_back(enn);
    }

    return operations;
}


