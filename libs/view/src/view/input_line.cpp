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

#include "view/input_line.hpp"
#include <utility>

namespace {
    /// Returns the position of the character that precedes the given position.
    std::string::size_type previous_char(const std::string& /* text */, const std::string::size_type position)
    {
        return position - 1;
    }

    /// Checks whether the character separates words.
    bool is_word_separator(const char ch)
    {
        return (' ' == ch) || ('\t' == ch);
    }

    /// Returns the position that follows the character at the given position.
    std::string::size_type next_char(const std::string& /* text */, const std::string::size_type position)
    {
        return position + 1;
    }
}

namespace View {
    bool InputLine::insert(const std::string_view text)
    {
        if (text.empty()) {
            return false;
        }

        text_.insert(cursor_, text);
        cursor_ += text.size();

        return true;
    }

    bool InputLine::backspace()
    {
        if (0 == cursor_) {
            return false;
        }

        const auto start = previous_char(text_, cursor_);
        text_.erase(start, cursor_ - start);
        cursor_ = start;

        return true;
    }

    bool InputLine::erase()
    {
        if (cursor_ >= text_.size()) {
            return false;
        }

        text_.erase(cursor_, next_char(text_, cursor_) - cursor_);

        return true;
    }

    bool InputLine::move_left()
    {
        if (0 == cursor_) {
            return false;
        }

        cursor_ = previous_char(text_, cursor_);

        return true;
    }

    bool InputLine::move_right()
    {
        if (cursor_ >= text_.size()) {
            return false;
        }

        cursor_ = next_char(text_, cursor_);

        return true;
    }

    bool InputLine::move_home()
    {
        if (0 == cursor_) {
            return false;
        }

        cursor_ = 0;

        return true;
    }

    bool InputLine::move_end()
    {
        if (cursor_ == text_.size()) {
            return false;
        }

        cursor_ = text_.size();

        return true;
    }

    bool InputLine::move_word_left()
    {
        const auto start = word_start();

        if (start == cursor_) {
            return false;
        }

        cursor_ = start;

        return true;
    }

    bool InputLine::move_word_right()
    {
        const auto end = word_end();

        if (end == cursor_) {
            return false;
        }

        cursor_ = end;

        return true;
    }

    bool InputLine::kill_word_left()
    {
        const auto start = word_start();

        if (start == cursor_) {
            return false;
        }

        text_.erase(start, cursor_ - start);
        cursor_ = start;

        return true;
    }

    bool InputLine::kill_word_right()
    {
        const auto end = word_end();

        if (end == cursor_) {
            return false;
        }

        text_.erase(cursor_, end - cursor_);

        return true;
    }

    bool InputLine::assign(const std::string_view text)
    {
        if ((text == text_) && (cursor_ == text_.size())) {
            return false;
        }

        text_.assign(text);
        cursor_ = text_.size();

        return true;
    }

    std::string InputLine::take()
    {
        cursor_ = 0;

        return std::exchange(text_, {});
    }

    std::string::size_type InputLine::word_start() const
    {
        auto position = cursor_;

        while ((position > 0) && is_word_separator(text_[position - 1])) {
            --position;
        }

        while ((position > 0) && !is_word_separator(text_[position - 1])) {
            --position;
        }

        return position;
    }

    std::string::size_type InputLine::word_end() const
    {
        auto position = cursor_;

        while ((position < text_.size()) && is_word_separator(text_[position])) {
            ++position;
        }

        while ((position < text_.size()) && !is_word_separator(text_[position])) {
            ++position;
        }

        return position;
    }
}
