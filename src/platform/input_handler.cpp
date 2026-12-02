#include "platform/input_handler.hpp"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <stdexcept>
#include <unistd.h>

namespace nao::platform {
    int InputHandler::open_restricted(const char* path, int flags, void* /*user_data*/) {
        const int open_flags = (flags & ~O_ACCMODE) | O_RDWR | O_NONBLOCK;
        const int fd = ::open(path, open_flags);
        if (fd < 0) {
            return -errno;
        }
        return fd;
    }

    void InputHandler::close_restricted(int fd, void* /*user_data*/) {
        if (fd >= 0) {
            ::close(fd);
        }
    }

    InputHandler::InputHandler(int screen_w, int screen_h, const std::string& seat)
        : pointer_(screen_w, screen_h) {
        try {
            init_libinput(seat);
        } catch (...) {
            cleanup();
            throw;
        }
    }

    InputHandler::~InputHandler() {
        cleanup();
    }

    void InputHandler::init_libinput(const std::string& seat) {
        udev_ = udev_new();
        if (!udev_) {
            throw std::runtime_error("InputHandler: udev_new failed");
        }

        li_ = libinput_udev_create_context(&kInterface_, this, udev_);
        if (!li_) {
            throw std::runtime_error("InputHandler: libinput_udev_create_context failed");
        }

        const char* seat_name = seat.empty() ? "seat0" : seat.c_str();
        if (libinput_udev_assign_seat(li_, seat_name) != 0) {
            throw std::runtime_error(
                std::string("InputHandler: libinput_udev_assign_seat failed for seat '") + seat_name + "'"
            );
        }

        if (libinput_dispatch(li_) != 0) {
            std::cerr << "InputHandler: initial libinput_dispatch warning\n";
        }
    }

    void InputHandler::set_screen_size(int screen_w, int screen_h) noexcept {
        pointer_.set_screen_size(screen_w, screen_h);
    }

    void InputHandler::set_app_slots(std::vector<nao::model::AppSlot> slots) {
        pointer_.set_app_slots(std::move(slots));
    }

    void InputHandler::set_on_pointer_event(PointerEventCallback cb) {
        pointer_.set_on_pointer_event(std::move(cb));
    }

    void InputHandler::set_on_slot_click(SlotClickCallback cb) {
        pointer_.set_on_slot_click(std::move(cb));
    }

    void InputHandler::set_on_key_event(KeyEventCallback cb) {
        keyboard_.set_on_key_event(std::move(cb));
    }

    int InputHandler::fd() const noexcept {
        return li_ ? libinput_get_fd(li_) : -1;
    }

    bool InputHandler::poll_and_dispatch(int timeout_ms) {
        if (!li_) {
            return false;
        }

        const int input_fd = libinput_get_fd(li_);
        if (input_fd < 0) {
            return false;
        }

        pollfd pfd{};
        pfd.fd = input_fd;
        pfd.events = POLLIN;

        const int poll_rc = ::poll(&pfd, 1, timeout_ms);
        if (poll_rc < 0) {
            if (errno == EINTR) {
                return false;
            }
            std::cerr << "InputHandler: poll error: " << std::strerror(errno) << "\n";
            return false;
        }

        if (poll_rc > 0 && (pfd.revents & POLLIN)) {
            if (libinput_dispatch(li_) != 0) {
                std::cerr << "InputHandler: libinput_dispatch failed\n";
                return false;
            }
        }

        bool handled_any = false;
        while (libinput_event* ev = libinput_get_event(li_)) {
            handled_any = true;
            process_event(ev);
            libinput_event_destroy(ev);
        }

        return handled_any;
    }

    void InputHandler::process_event(libinput_event* ev) {
        if (!ev) {
            return;
        }

        const enum libinput_event_type type = libinput_event_get_type(ev);
        switch (type) {
            case LIBINPUT_EVENT_POINTER_MOTION:
                pointer_.handle_pointer_motion(libinput_event_get_pointer_event(ev));
                break;
            case LIBINPUT_EVENT_POINTER_MOTION_ABSOLUTE:
                pointer_.handle_pointer_motion_abs(libinput_event_get_pointer_event(ev));
                break;
            case LIBINPUT_EVENT_POINTER_BUTTON:
                pointer_.handle_pointer_button(libinput_event_get_pointer_event(ev));
                break;
            case LIBINPUT_EVENT_POINTER_SCROLL_WHEEL:
            case LIBINPUT_EVENT_POINTER_SCROLL_FINGER:
            case LIBINPUT_EVENT_POINTER_SCROLL_CONTINUOUS:
                pointer_.handle_pointer_scroll(libinput_event_get_pointer_event(ev));
                break;
            case LIBINPUT_EVENT_TOUCH_DOWN:
                pointer_.handle_touch_down(libinput_event_get_touch_event(ev));
                break;
            case LIBINPUT_EVENT_TOUCH_MOTION:
                pointer_.handle_touch_motion(libinput_event_get_touch_event(ev));
                break;
            case LIBINPUT_EVENT_TOUCH_UP:
                pointer_.handle_touch_up(libinput_event_get_touch_event(ev));
                break;
            case LIBINPUT_EVENT_KEYBOARD_KEY:
                keyboard_.handle_keyboard_key(libinput_event_get_keyboard_event(ev));
                break;
            default:
                break;
        }
    }

    void InputHandler::cleanup() noexcept {
        if (li_) {
            libinput_unref(li_);
            li_ = nullptr;
        }
        if (udev_) {
            udev_unref(udev_);
            udev_ = nullptr;
        }
    }
} // namespace nao::platform