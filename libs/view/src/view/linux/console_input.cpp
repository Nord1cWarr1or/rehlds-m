/*
 * Half Life 1 SDK License
 * Copyright(c) Valve Corp
 *
 * DISCLAIMER OF WARRANTIES. THE HALF LIFE 1 SDK AND ANY OTHER MATERIAL
 * DOWNLOADED BY LICENSEE IS PROVIDED "AS IS". VALVE AND ITS SUPPLIERS
 * DISCLAIM ALL WARRANTIES WITH RESPECT TO THE SDK, EITHER EXPRESS OR IMPLIED,
 * INCLUDING, BUT NOT LIMITED TO, IMPLIED WARRANTIES OF MERCHANTABILITY,
 * NON-INFRINGEMENT, TITLE AND FITNESS FOR A PARTICULAR PURPOSE.
 *
 * LIMITATION OF LIABILITY. IN NO EVENT SHALL VALVE OR ITS SUPPLIERS BE LIABLE
 * FOR ANY SPECIAL, INCIDENTAL, INDIRECT, OR CONSEQUENTIAL DAMAGES WHATSOEVER
 * (INCLUDING, WITHOUT LIMITATION, DAMAGES FOR LOSS OF BUSINESS PROFITS,
 * BUSINESS INTERRUPTION, LOSS OF BUSINESS INFORMATION, OR ANY OTHER PECUNIARY
 * LOSS) ARISING OUT OF THE USE OF OR INABILITY TO USE THE ENGINE AND/OR THE
 * SDK, EVEN IF VALVE HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
 *
 * For commercial use, contact: sourceengine@valvesoftware.com
 */

#include "view/console_input.hpp"
#include "util/linux/system/error.hpp"
#include "util/logger.hpp"
#include "util/utf8.hpp"
#include "view/escape_sequence.hpp"
#include "view/linux/terminal_settings.hpp"
#include "view/linux/tty_redirect.hpp"
#include <array>
#include <poll.h>
#include <string>
#include <unistd.h>
#include <utility>

namespace {
    /// How long to wait for the rest of an escape sequence before treating ESC as a lone key press.
    constexpr auto escape_timeout_msec = 50;

    /// How long to wait for the remaining bytes of a multi-byte UTF-8 character.
    constexpr auto utf8_timeout_msec = 50;

    /// Reads a byte from the standard input; returns 0 on end of input or error.
    int read_char_from_stdin()
    {
        unsigned char input_char = 0;
        const auto bytes_read = ::read(STDIN_FILENO, &input_char, 1);

        if (-1 == bytes_read) {
            Util::log_error("Failed to read from terminal: {}", Util::get_last_error_string());
            return 0;
        }

        return (1 == bytes_read) ? input_char : 0;
    }

    /// Reads a byte from the standard input if one arrives in time; returns -1 otherwise.
    int read_char_from_stdin(const int timeout_msec)
    {
        ::pollfd pfd{STDIN_FILENO, POLLIN, 0};

        if (::poll(&pfd, 1, timeout_msec) <= 0) {
            return -1;
        }

        const auto input_char = read_char_from_stdin();

        return (0 == input_char) ? -1 : input_char;
    }
}

namespace View {
    void ConsoleInput::handle_escape()
    {
        const auto key = decode_escape_sequence([] {
            return read_char_from_stdin(escape_timeout_msec);
        });

        switch (key) {
            case EscapeKey::none: break;
            case EscapeKey::up: handle_up_arrow(); break;
            case EscapeKey::down: handle_down_arrow(); break;
            case EscapeKey::left: handle_left_arrow(); break;
            case EscapeKey::right: handle_right_arrow(); break;
            case EscapeKey::home: handle_home(); break;
            case EscapeKey::end: handle_end(); break;
            case EscapeKey::delete_char: handle_delete(); break;
            case EscapeKey::word_left: editor_->apply(&InputLine::move_word_left); break;
            case EscapeKey::word_right: editor_->apply(&InputLine::move_word_right); break;
            case EscapeKey::kill_word_left: editor_->apply(&InputLine::kill_word_left); break;
            case EscapeKey::kill_word_right: editor_->apply(&InputLine::kill_word_right); break;
        }
    }

    int ConsoleInput::handle_utf8_input(const int lead)
    {
        const auto length = Util::utf8::sequence_length(static_cast<unsigned char>(lead));

        if (length < 2) {
            return 0;
        }

        std::string bytes(1, static_cast<std::string::value_type>(lead));

        while (bytes.size() < length) {
            const auto next = read_char_from_stdin(utf8_timeout_msec);

            if (next < 0) {
                return 0;
            }

            // A byte that cannot continue the character starts the next input
            if (!Util::utf8::is_continuation(static_cast<unsigned char>(next))) {
                return next;
            }

            bytes.push_back(static_cast<std::string::value_type>(next));
        }

        if (Util::utf8::is_printable_char(bytes)) {
            editor_->apply(&InputLine::insert, bytes);
        }

        return 0;
    }

    void ConsoleInput::read_input()
    {
        const ScopedTerminalSettings terminal_settings{};
        const ScopedTtyRedirect tty_redirect{};

        std::array<::pollfd, 1> pfd{{{STDIN_FILENO, POLLIN, 0}}};
        constexpr ::nfds_t pfd_size = 1;
        constexpr auto timeout_msec = 100;
        auto next_char = 0; // A byte already read that has not been handled yet

        while (running_) {
            auto input_char = std::exchange(next_char, 0);

            if (0 == input_char) {
                if (::poll(pfd.data(), pfd_size, timeout_msec) <= 0) {
                    continue;
                }

                input_char = read_char_from_stdin();
            }

            switch (input_char) {
                case '\0': continue;
                case '\n': handle_newline(); break;
                case '\x1B': handle_escape(); break;
                case '\x7F': handle_backspace(); break;
                case '\b': editor_->apply(&InputLine::kill_word_left); break;   // Ctrl+Backspace
                case '\x17': editor_->apply(&InputLine::kill_word_left); break; // Ctrl+W
                case '\t': handle_tab(); break;
                default:
                    if (input_char < 0x80) {
                        handle_char(static_cast<std::string::value_type>(input_char));
                    }
                    else {
                        next_char = handle_utf8_input(input_char);
                    }

                    break;
            }
        }
    }
}
