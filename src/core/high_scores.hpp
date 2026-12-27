#pragma once

#include <array>
#include <filesystem>

namespace pac {

// Top three, best first, kept in a small text file.
class HighScores {
public:
    explicit HighScores(std::filesystem::path file);  // a missing or broken file is fine

    long best() const { return scores_.front(); }
    const std::array<long, 3>& all() const { return scores_; }
    bool submit(long score);  // saves and returns true if it made the table

private:
    bool save() const;

    std::filesystem::path file_;
    std::array<long, 3> scores_{2150, 2050, 1900};  // the 2021 records, still to be beaten
};

}  // namespace pac
