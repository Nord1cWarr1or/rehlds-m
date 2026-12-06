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

#include "view/input_line_editor.hpp"
#include "util/utf8.hpp"

namespace {
    /// An unterminated output fragment longer than this is written out as a line of its own.
    constexpr std::string::size_type max_partial_output_columns = 160;

    /// Returns the length of the text up to and including its last newline.
    std::string::size_type complete_lines_length(const std::string_view text)
    {
        const auto last_newline = text.rfind('\n');

        return (std::string_view::npos == last_newline) ? 0 : (last_newline + 1);
    }

    /// Returns the column the text ends at when it starts at the given column (tab stops every 8 columns).
    std::string::size_type advance_columns(const std::string_view text, std::string::size_type column = 0)
    {
        constexpr std::string::size_type tab_width = 8;

        for (const auto ch : text) {
            if ('\t' == ch) {
                column = ((column / tab_width) + 1) * tab_width;
            }
            else if (!Util::utf8::is_continuation(static_cast<unsigned char>(ch))) {
                ++column;
            }
        }

        return column;
    }
}

namespace View {
    InputLineEditor::InputLineEditor(std::ostream& stream) : stream_(stream)
    {
    }

    std::string InputLineEditor::line() const
    {
        const std::lock_guard lock{mutex_};

        return line_.text();
    }

    std::string InputLineEditor::submit_line()
    {
        const std::lock_guard lock{mutex_};

        // Leave only the command in the console history; the partial output moves to the next row
        if (!partial_output_.empty()) {
            erase_rendered();
            stream_ << line_.text();
        }
        else if (line_.cursor() != line_.text().size()) {
            stream_ << '\r' << line_.text();
        }

        stream_ << '\n';
        rendered_columns_ = 0;

        auto text = line_.take();
        refresh();
        stream_.flush();

        return text;
    }

    void InputLineEditor::write_output(const std::string_view text)
    {
        const std::lock_guard lock{mutex_};

        if (line_.empty()) {
            // The partial output is already on screen with the cursor right after it: just append
            stream_ << text;
            partial_output_.append(text);
            partial_output_.erase(0, complete_lines_length(partial_output_));

            if (advance_columns(partial_output_) > max_partial_output_columns) {
                stream_ << '\n';
                partial_output_.clear();
            }

            rendered_columns_ = advance_columns(partial_output_);
        }
        else {
            erase_rendered();
            partial_output_.append(text);

            const auto complete_length = complete_lines_length(partial_output_);
            stream_ << std::string_view{partial_output_}.substr(0, complete_length);
            partial_output_.erase(0, complete_length);

            if (advance_columns(partial_output_) > max_partial_output_columns) {
                stream_ << partial_output_ << '\n';
                partial_output_.clear();
            }

            refresh();
        }

        stream_.flush();
    }

    void InputLineEditor::refresh()
    {
        const auto& text = line_.text();
        const auto columns = advance_columns(text, advance_columns(partial_output_));

        if ((0 == columns) && (0 == rendered_columns_)) {
            return;
        }

        stream_ << '\r' << partial_output_ << text;

        // Blank out what is left of a longer line drawn before
        const auto padding = (rendered_columns_ > columns) ? (rendered_columns_ - columns) : 0;
        stream_ << std::string(padding, ' ');

        // Place the cursor by reprinting the text before it
        if ((padding != 0) || (line_.cursor() != text.size())) {
            stream_ << '\r' << partial_output_ << std::string_view{text}.substr(0, line_.cursor());
        }

        rendered_columns_ = columns;
    }

    void InputLineEditor::erase_rendered()
    {
        if (0 == rendered_columns_) {
            return;
        }

        stream_ << '\r' << std::string(rendered_columns_, ' ') << '\r';
        rendered_columns_ = 0;
    }
}
