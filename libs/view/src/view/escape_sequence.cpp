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

#include "view/escape_sequence.hpp"
#include <array>
#include <cstddef>

namespace {
    using View::EscapeKey;

    /// The longest parameter list accepted in a control sequence.
    constexpr std::size_t max_parameters = 4;

    /// The xterm modifier parameter is 1 + a bit mask of Shift (1), Alt (2) and Ctrl (4).
    bool has_alt_or_ctrl(const int modifier)
    {
        constexpr auto alt_or_ctrl_mask = 2 | 4;

        return (modifier > 1) && (((modifier - 1) & alt_or_ctrl_mask) != 0);
    }

    /// Maps a "ESC [ number ~" sequence.
    EscapeKey decode_tilde_sequence(const int number, const int modifier)
    {
        switch (number) {
            case 1:
            case 7: return EscapeKey::home;
            case 4:
            case 8: return EscapeKey::end;
            case 3: return has_alt_or_ctrl(modifier) ? EscapeKey::kill_word_right : EscapeKey::delete_char;
            default: return EscapeKey::none;
        }
    }

    /// Maps the final letter of a cursor key sequence.
    EscapeKey decode_cursor_key(const int final_byte, const int modifier)
    {
        const auto word = has_alt_or_ctrl(modifier);

        switch (final_byte) {
            case 'A': return EscapeKey::up;
            case 'B': return EscapeKey::down;
            case 'C': return word ? EscapeKey::word_right : EscapeKey::right;
            case 'D': return word ? EscapeKey::word_left : EscapeKey::left;
            case 'H': return EscapeKey::home;
            case 'F': return EscapeKey::end;
            case 'c': return EscapeKey::word_right; // urxvt Ctrl+Right ("ESC O c")
            case 'd': return EscapeKey::word_left;  // urxvt Ctrl+Left ("ESC O d")
            default: return EscapeKey::none;
        }
    }

    /// Decodes the rest of a "ESC [" or "ESC O" sequence.
    EscapeKey decode_control_sequence(const std::function<int()>& read_byte)
    {
        std::array<int, max_parameters> parameters{};
        std::size_t count = 0;
        auto has_digits = false;

        for (auto byte = read_byte();; byte = read_byte()) {
            if (byte < 0) {
                return EscapeKey::none;
            }

            if ((byte >= '0') && (byte <= '9')) {
                if (0 == count) {
                    count = 1;
                }

                constexpr auto max_value = 1000;
                auto& value = parameters[count - 1];
                value = (value < max_value) ? ((value * 10) + (byte - '0')) : value;
                has_digits = true;
                continue;
            }

            if (';' == byte) {
                if (count >= max_parameters) {
                    return EscapeKey::none;
                }

                count = (0 == count) ? 2 : (count + 1);
                continue;
            }

            if ((byte < 0x40) || (byte > 0x7E)) {
                return EscapeKey::none;
            }

            // Linux console function keys: "ESC [ [ A"
            if (('[' == byte) && (0 == count)) {
                read_byte();
                return EscapeKey::none;
            }

            if ('~' == byte) {
                return has_digits ? decode_tilde_sequence(parameters[0], parameters[1]) : EscapeKey::none;
            }

            // "ESC [ 1 ; 5 D" carries the modifier last; urxvt sends "ESC [ 5 D"
            const auto modifier = (count > 0) ? parameters[count - 1] : 1;

            return decode_cursor_key(byte, modifier);
        }
    }
}

namespace View {
    EscapeKey decode_escape_sequence(const std::function<int()>& read_byte)
    {
        switch (read_byte()) {
            case '[':
            case 'O': return decode_control_sequence(read_byte);
            case 'b': return EscapeKey::word_left;
            case 'f': return EscapeKey::word_right;
            case 'd': return EscapeKey::kill_word_right;
            case '\x7F':
            case '\b': return EscapeKey::kill_word_left;
            default: return EscapeKey::none;
        }
    }
}
