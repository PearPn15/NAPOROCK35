#ifndef BASE_H
#define BASE_H

#include <cstdint>
#include <vector>
#include <cassert>
#include <algorithm>

// Entity: đại diện cho một entity ID
struct Entity {
    uint16_t id;
    
    Entity() : id(0) {}
    explicit Entity(uint16_t id) : id(id) {}
    
    bool operator==(const Entity& other) const { return id == other.id; }
    bool operator!=(const Entity& other) const { return id != other.id; }
    bool operator<(const Entity& other) const { return id < other.id; }
};

// Enn: đại diện cho một thao tác xoay (x, y, n)
struct Enn {
    uint16_t data; // 0b_0_xxxxx_yyyyy_nnnnn
    
    Enn() : data(0) {}
    
    static Enn new_enn(size_t x, size_t y, size_t n) {
        assert(x < 24);
        assert(y < 24);
        assert(2 <= n && n <= 24);
        assert(x + n <= 24);
        assert(y + n <= 24);
        uint16_t encoded = ((x << 10) | (y << 5) | n);
        Enn enn;
        enn.data = encoded;
        return enn;
    }
    
    size_t x() const { return (data >> 10) & 0b11111; }
    size_t y() const { return (data >> 5) & 0b11111; }
    size_t n() const { return data & 0b11111; }
    
    bool operator==(const Enn& other) const { return data == other.data; }
};

// Field: đại diện cho bàn chơi
class Field {
private:
    size_t size_;
    std::vector<Entity> inner_;
    
public:
    Field() : size_(0) {}
    
    // Tạo Field từ ma trận 2D
    Field(size_t size, const std::vector<std::vector<uint16_t>>& data) {
        assert(size >= 4 && size <= 24);
        assert(size % 2 == 0);
        assert(data.size() == size);
        
        size_ = size;
        inner_.resize(size * size);
        
        std::vector<uint8_t> flg(size * size / 2, 0);
        
        for (size_t i = 0; i < size; i++) {
            assert(data[i].size() == size);
            for (size_t j = 0; j < size; j++) {
                uint16_t entity_id = data[i][j];
                assert(entity_id < size * size / 2);
                if (flg[entity_id] >= 2) {
                    assert(false && "more than two of the same entity id");
                }
                flg[entity_id]++;
                inner_[i * size + j] = Entity(entity_id);
            }
        }
    }
    
    size_t size() const { return size_; }
    
    const Entity& get(size_t x, size_t y) const {
        assert(x < size_ && y < size_);
        return inner_[x + y * size_];
    }
    
    Entity& get_mut(size_t x, size_t y) {
        assert(x < size_ && y < size_);
        return inner_[x + y * size_];
    }
    
    const Entity& operator()(size_t x, size_t y) const {
        return get(x, y);
    }
    
    Entity& operator()(size_t x, size_t y) {
        return get_mut(x, y);
    }
    
    // Thực hiện thao tác "guide" (xoay)
    void guide(const Enn& enn) {
        size_t x = enn.x();
        size_t y = enn.y();
        size_t n = enn.n();
        
        assert(x + n <= size_);
        assert(y + n <= size_);
        
        for (size_t i = 0; i < (n + 1) / 2; i++) {
            for (size_t j = 0; j < n / 2; j++) {
                // Lưu giá trị trước khi thay đổi
                Entity temp = inner_[(x + i) + (y + j) * size_];
                inner_[(x + i) + (y + j) * size_] = inner_[(x + j) + (y + n - 1 - i) * size_];
                inner_[(x + j) + (y + n - 1 - i) * size_] = inner_[(x + n - 1 - i) + (y + n - 1 - j) * size_];
                inner_[(x + n - 1 - i) + (y + n - 1 - j) * size_] = inner_[(x + n - 1 - j) + (y + i) * size_];
                inner_[(x + n - 1 - j) + (y + i) * size_] = temp;
            }
        }
    }
    
    // Đếm số cặp đã được ghép
    size_t pairs() const {
        size_t count = 0;
        // Đếm cặp ngang
        for (size_t i = 0; i < size_; i++) {
            for (size_t j = 0; j < size_ - 1; j++) {
                if (get(j, i) == get(j + 1, i)) {
                    count++;
                }
            }
        }
        // Đếm cặp dọc
        for (size_t i = 0; i < size_ - 1; i++) {
            for (size_t j = 0; j < size_; j++) {
                if (get(j, i) == get(j, i + 1)) {
                    count++;
                }
            }
        }
        return count;
    }
    
    // Tính hash của field
    uint64_t get_hash() const {
        uint64_t r = 0;
        uint64_t e = 1;
        for (const auto& entity : inner_) {
            r ^= (static_cast<uint64_t>(entity.id) * e);
            e = e * 0x7bf9e817bec74efbULL;
        }
        return r;
    }
    
    Field clone() const {
        Field f;
        f.size_ = size_;
        f.inner_ = inner_;
        return f;
    }
};

#endif // BASE_H

