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

#include "view/input_line.hpp"
#include <functional>
#include <iostream>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace View {
    /**
     * @brief Renders the console input line and keeps it intact while other output is printed.
     *
     * The editor owns the \c InputLine and a mutex that serializes every change of the line together with
     * the terminal output it causes. The input thread edits the line through \c apply; the console output
     * (engine text and log messages) goes through \c write_output, which erases the rendered line, writes
     * the text and draws the line again, so the output never overwrites what the user is typing.
     *
     * Console output is line-based but may arrive in fragments (the engine's echo command prints each
     * argument separately). A trailing fragment without a newline is kept and drawn in front of the input
     * line until the rest of its line arrives, so it is visible at once and never overwritten.
     *
     * Rendering uses only carriage returns and spaces: the whole row is reprinted after every change.
     * The row is assumed to fit into the terminal width, one column per character.
     */
    class InputLineEditor final {
      public:
        /**
         * @brief Constructs a new InputLineEditor object.
         *
         * @param stream The stream the input line is rendered to.
         */
        explicit InputLineEditor(std::ostream& stream = std::cout);

        /// Move constructor.
        InputLineEditor(InputLineEditor&&) = delete;

        /// Copy constructor.
        InputLineEditor(const InputLineEditor&) = delete;

        /// Move assignment operator.
        InputLineEditor& operator=(InputLineEditor&&) = delete;

        /// Copy assignment operator.
        InputLineEditor& operator=(const InputLineEditor&) = delete;

        /// Destructor.
        ~InputLineEditor() = default;

        /**
         * @brief Applies an editing operation to the input line and refreshes the rendered line if needed.
         *
         * @param operation An \c InputLine member function (or any callable taking \c InputLine&)
         * returning \c true when the line has changed.
         * @param args Arguments forwarded to the operation.
         */
        template <typename Operation, typename... Args>
        void apply(Operation&& operation, Args&&... args);

        /// Returns a copy of the current input line text.
        [[nodiscard]] std::string line() const;

        /// Moves the rendered line to the console history and returns its text, leaving the input line empty.
        std::string submit_line();

        /**
         * @brief Writes console output while keeping the input line intact.
         *
         * Complete lines are written above the input line; an unterminated tail is kept in front of it.
         *
         * @param text The text to write.
         */
        void write_output(std::string_view text);

        /**
         * @brief Runs a function that writes to the console while the input line is erased from the screen.
         *
         * @param fn The function to run. It must not call back into the editor.
         */
        template <typename Function>
        void with_suspended(Function&& fn);

      private:
        /// Draws the input line and places the cursor. The mutex must be held.
        void refresh();

        /// Erases the rendered input line from the screen. The mutex must be held.
        void erase_rendered();

        /// Guards the input line and the terminal output.
        mutable std::mutex mutex_{};

        /// The stream the input line is rendered to.
        std::ostream& stream_;

        /// The input line.
        InputLine line_{};

        /// The unterminated tail of the console output, drawn in front of the input line.
        std::string partial_output_{};

        /// The number of columns the rendered row (partial output and input line) currently occupies.
        std::string::size_type rendered_columns_{};
    };

    template <typename Operation, typename... Args>
    void InputLineEditor::apply(Operation&& operation, Args&&... args)
    {
        const std::lock_guard lock{mutex_};

        if (std::invoke(std::forward<Operation>(operation), line_, std::forward<Args>(args)...)) {
            refresh();
            stream_.flush();
        }
    }

    template <typename Function>
    void InputLineEditor::with_suspended(Function&& fn)
    {
        const std::lock_guard lock{mutex_};

        erase_rendered();
        std::forward<Function>(fn)();
        refresh();
        stream_.flush();
    }
}
