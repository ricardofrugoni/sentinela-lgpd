#include "password.hpp"

#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include <cstdlib>
#include <stdexcept>
#include <utility>

#include "file_io.hpp"
#include "sentinela/map_cipher.hpp"

namespace sentinela::cli {
namespace {

std::string first_line(std::string text) {
    const std::size_t end = text.find_first_of("\r\n");
    std::string line = text.substr(0, end);
    secure_wipe(text);
    return line;
}

Password validated(std::string value) {
    if (value.empty()) throw std::runtime_error("a senha do mapa não pode ser vazia");
    return Password(std::move(value));
}

class Terminal {
public:
    Terminal() : fd_(::open("/dev/tty", O_RDWR | O_CLOEXEC)) {
        if (fd_ < 0) {
            throw std::runtime_error("o mapa está cifrado: informe a senha com --password-file ou " +
                                     std::string(kPasswordVariable));
        }
    }
    ~Terminal() { ::close(fd_); }
    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    void write(std::string_view text) const {
        if (::write(fd_, text.data(), text.size()) < 0) throw std::runtime_error("falha ao escrever no terminal");
    }

    std::string read_line_without_echo() const {
        termios original{};
        const bool is_terminal = ::tcgetattr(fd_, &original) == 0;
        termios silent = original;
        silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        if (is_terminal) ::tcsetattr(fd_, TCSAFLUSH, &silent);
        std::string line;
        char c = 0;
        while (::read(fd_, &c, 1) == 1 && c != '\n') line.push_back(c);
        if (is_terminal) ::tcsetattr(fd_, TCSAFLUSH, &original);
        write("\n");
        return line;
    }

private:
    int fd_;
};

}  // namespace

Password::Password(std::string value) : value_(std::move(value)) {}
Password::~Password() { secure_wipe(value_); }
Password::Password(Password&& other) noexcept : value_(std::exchange(other.value_, {})) {}

Password& Password::operator=(Password&& other) noexcept {
    if (this != &other) {
        secure_wipe(value_);
        value_ = std::exchange(other.value_, {});
    }
    return *this;
}

std::optional<Password> configured_password(const std::optional<std::string>& password_file) {
    if (password_file) return validated(first_line(read_file(*password_file)));
    if (const char* value = std::getenv(kPasswordVariable.data())) return validated(value);
    return std::nullopt;
}

Password prompt_password(std::string_view question) {
    const Terminal terminal;
    terminal.write(question);
    return validated(terminal.read_line_without_echo());
}

}  // namespace sentinela::cli
