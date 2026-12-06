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

#include <string>
#include <string_view>

namespace View {
    /**
     * @brief The text and the cursor of the console input line.
     *
     * Pure state without any terminal output, so every editing rule can be tested in isolation.
     * The text is stored as UTF-8; cursor moves and deletions step over whole characters.
     * Each editing operation returns \c true when it changed the text or the cursor position,
     * which tells the caller whether the rendered line has to be refreshed.
     */
    class InputLine final {
      public:
        /// Returns the current text.
        [[nodiscard]] const std::string& text() const noexcept;

        /// Returns the cursor position (a byte offset into the text).
        [[nodiscard]] std::string::size_type cursor() const noexcept;

        /// Returns \c true if the line contains no text.
        [[nodiscard]] bool empty() const noexcept;

        /// Inserts text at the cursor position and moves the cursor past it.
        bool insert(std::string_view text);

        /// Removes the character before the cursor.
        bool backspace();

        /// Removes the character at the cursor position.
        bool erase();

        /// Moves the cursor one character to the left.
        bool move_left();

        /// Moves the cursor one character to the right.
        bool move_right();

        /// Moves the cursor to the beginning of the line.
        bool move_home();

        /// Moves the cursor to the end of the line.
        bool move_end();

        /// Moves the cursor to the beginning of the word before it (words are separated by whitespace).
        bool move_word_left();

        /// Moves the cursor to the end of the word after it (words are separated by whitespace).
        bool move_word_right();

        /// Removes the text from the beginning of the word before the cursor up to the cursor.
        bool kill_word_left();

        /// Removes the text from the cursor up to the end of the word after it.
        bool kill_word_right();

        /// Replaces the whole text and moves the cursor to its end.
        bool assign(std::string_view text);

        /// Returns the text and leaves the line empty.
        std::string take();

      private:
        /// Returns the position where the word before the cursor begins.
        [[nodiscard]] std::string::size_type word_start() const;

        /// Returns the position where the word after the cursor ends.
        [[nodiscard]] std::string::size_type word_end() const;

        /// The current text.
        std::string text_{};

        /// The cursor position (a byte offset into the text).
        std::string::size_type cursor_{};
    };

    inline const std::string& InputLine::text() const noexcept
    {
        return text_;
    }

    inline std::string::size_type InputLine::cursor() const noexcept
    {
        return cursor_;
    }

    inline bool InputLine::empty() const noexcept
    {
        return text_.empty();
    }
}
