#pragma once

#include "model/shell_layout.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <cstddef>

namespace nao::shell {
    int hover_style_to_index(HoverStyle style) noexcept;
    HoverStyle hover_style_from_index(int index) noexcept;

    class HoverTracker {
    public:
        int hovered_index() const noexcept { return hovered_index_; }
        bool has_hover() const noexcept { return hovered_index_ >= 0; }
        void clear() noexcept { hovered_index_ = -1; }

        template <typename Item>
        int update(const Item* items, std::size_t count, double px, double py) noexcept {
            hovered_index_ = -1;
            if (items == nullptr) {
                return hovered_index_;
            }
            for (std::size_t i = 0; i < count; ++i) {
                if (items[i].rect.contains(px, py)) {
                    hovered_index_ = static_cast<int>(i);
                    break;
                }
            }
            return hovered_index_;
        }

    private:
        int hovered_index_ = -1;
    };
} // namespace nao::shell