#include "core/high_scores.hpp"

#include <algorithm>
#include <fstream>
#include <functional>
#include <system_error>
#include <utility>

namespace pac {

HighScores::HighScores(std::filesystem::path file) : file_(std::move(file)) {
    std::ifstream in(file_);
    std::array<long, 3> loaded{};
    for (long& s : loaded)
        if (!(in >> s) || s < 0) return;
    std::ranges::sort(loaded, std::greater{});
    scores_ = loaded;
}

bool HighScores::submit(long score) {
    if (score <= scores_.back()) return false;
    scores_.back() = score;
    std::ranges::sort(scores_, std::greater{});
    return save();
}

// Written aside and renamed, so a crash cannot leave a half-written table.
bool HighScores::save() const {
    std::filesystem::path aside = file_;
    aside += ".tmp";
    {
        std::ofstream out(aside, std::ios::trunc);
        for (const long s : scores_) out << s << '\n';
        if (!out.flush()) return false;
    }
    std::error_code error;
    std::filesystem::rename(aside, file_, error);
    return !error;
}

}  // namespace pac
