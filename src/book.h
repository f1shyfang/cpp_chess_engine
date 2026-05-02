#pragma once

#include "move.h"
#include "position.h"
#include <cstdint>
#include <string>
#include <vector>

uint64_t polyglot_key(const Position& pos);

class OpeningBook {
public:
    void set_path(std::string path);
    void set_enabled(bool e) { enabled_ = e; }
    bool enabled() const { return enabled_; }
    const std::string& path() const { return path_; }
    void reload();
    bool probe(const Position& pos, Move& out) const;

private:
    std::string path_;
    bool enabled_ = false;
    mutable std::vector<uint8_t> data_;
};
