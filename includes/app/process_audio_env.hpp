#pragma once

namespace nao::app {
    // Prepares user audio/DBus environment variables in the current process and,
    // when invoked after fork() under sudo, drops privileges to SUDO_GID/SUDO_UID.
    void prepare_child_audio_env_and_drop_privs() noexcept;
} // namespace nao::app