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
#include "view/utf8.hpp"

namespace {
    /// Returns the number of terminal columns the text occupies.
    std::string::size_type column_count(const std::string_view text)
    {
        return View::utf8::char_count(text);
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

        if (line_.cursor() != line_.text().size()) {
            stream_ << '\r' << line_.text();
        }

        stream_ << '\n';
        stream_.flush();
        rendered_columns_ = 0;

        return line_.take();
    }

    void InputLineEditor::write_output(const std::string_view text)
    {
        const std::lock_guard lock{mutex_};

        erase_rendered();
        stream_ << text;
        refresh();
        stream_.flush();
    }

    void InputLineEditor::refresh()
    {
        const auto& text = line_.text();
        const auto columns = column_count(text);

        if ((0 == columns) && (0 == rendered_columns_)) {
            return;
        }

        stream_ << '\r' << text;

        // Blank out what is left of a longer line drawn before
        const auto padding = (rendered_columns_ > columns) ? (rendered_columns_ - columns) : 0;
        stream_ << std::string(padding, ' ');

        // Place the cursor by reprinting the text before it
        if ((padding != 0) || (line_.cursor() != text.size())) {
            stream_ << '\r' << std::string_view{text}.substr(0, line_.cursor());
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
