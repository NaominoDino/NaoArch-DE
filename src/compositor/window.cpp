#include "compositor/window.hpp"

namespace nao::shell {
    Window::Window(std::string id, std::string title, nao::model::Rect bounds)
        : id_(std::move(id)), title_(std::move(title)), bounds_(bounds) {}

    bool Window::contains(double px, double py) const noexcept {
        if (!visible_) {
            return false;
        }
        return bounds_.contains(px, py);
    }

    bool Window::handle_pointer_move(double px, double py) {
        return contains(px, py);
    }

    bool Window::handle_pointer_press(double px, double py) {
        return contains(px, py);
    }
} // namespace nao::shell