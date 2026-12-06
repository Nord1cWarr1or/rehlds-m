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

#pragma once

#include <functional>

namespace View {
    /// Editing keys a terminal reports as escape sequences.
    enum class EscapeKey {
        none,           ///< A lone ESC, an incomplete or an unsupported sequence.
        up,             ///< Up arrow.
        down,           ///< Down arrow.
        left,           ///< Left arrow.
        right,          ///< Right arrow.
        home,           ///< Home.
        end,            ///< End.
        delete_char,    ///< Delete.
        word_left,      ///< Ctrl+Left, Alt+Left, Alt+B.
        word_right,     ///< Ctrl+Right, Alt+Right, Alt+F.
        kill_word_left, ///< Alt+Backspace.
        kill_word_right ///< Ctrl+Delete, Alt+D.
    };

    /**
     * @brief Decodes the escape sequence that follows an ESC byte.
     *
     * Understands the CSI (`ESC [`) and SS3 (`ESC O`) forms used by xterm, VTE, urxvt, the Linux console,
     * screen and tmux, plus the readline-style Alt combinations (`ESC b`, `ESC f`, `ESC d`, `ESC DEL`).
     *
     * @param read_byte Returns the next input byte, or a negative value when no byte arrives in time
     * (a lone ESC key press is not followed by anything).
     *
     * @return The decoded key, or \c EscapeKey::none.
     */
    [[nodiscard]] EscapeKey decode_escape_sequence(const std::function<int()>& read_byte);
}
