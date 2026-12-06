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

#include <cstddef>
#include <string>
#include <string_view>

/// UTF-8 helpers: validation of untrusted text (engine output, console input) and character navigation.
namespace Util::utf8 {
    /// The UTF-8 encoded replacement character U+FFFD.
    inline constexpr std::string_view replacement_character = "\xEF\xBF\xBD";

    /// Checks whether the byte continues a multi-byte sequence (10xxxxxx).
    [[nodiscard]] constexpr bool is_continuation(const unsigned char byte) noexcept
    {
        return 0x80U == (byte & 0xC0U);
    }

    /**
     * @brief Returns the length of the sequence a lead byte starts.
     *
     * @return 1-4, or 0 for a byte that cannot start a well-formed sequence (a continuation byte,
     * the overlong leads 0xC0/0xC1 or a lead above 0xF4).
     */
    [[nodiscard]] constexpr std::size_t sequence_length(const unsigned char lead) noexcept
    {
        if (lead < 0x80U) {
            return 1;
        }

        if ((lead >= 0xC2U) && (lead <= 0xDFU)) {
            return 2;
        }

        if ((lead >= 0xE0U) && (lead <= 0xEFU)) {
            return 3;
        }

        if ((lead >= 0xF0U) && (lead <= 0xF4U)) {
            return 4;
        }

        return 0;
    }

    /**
     * @brief Returns the length of the well-formed sequence the text starts with.
     *
     * Follows Unicode Table 3-7: overlong forms, UTF-16 surrogates and code points above U+10FFFF
     * are ill-formed.
     *
     * @return 1-4, or 0 when the text is empty or does not start with a well-formed sequence.
     */
    [[nodiscard]] constexpr std::size_t well_formed_length(const std::string_view text) noexcept
    {
        if (text.empty()) {
            return 0;
        }

        const auto lead = static_cast<unsigned char>(text[0]);
        const auto length = sequence_length(lead);

        if ((0 == length) || (length > text.size())) {
            return 0;
        }

        for (std::size_t i = 1; i < length; ++i) {
            if (!is_continuation(static_cast<unsigned char>(text[i]))) {
                return 0;
            }
        }

        if (length > 1) {
            // The second byte range is restricted for some leads
            const auto second = static_cast<unsigned char>(text[1]);

            switch (lead) {
                case 0xE0U: return (second >= 0xA0U) ? length : 0; // overlong
                case 0xEDU: return (second <= 0x9FU) ? length : 0; // surrogates
                case 0xF0U: return (second >= 0x90U) ? length : 0; // overlong
                case 0xF4U: return (second <= 0x8FU) ? length : 0; // above U+10FFFF
                default: break;
            }
        }

        return length;
    }

    /**
     * @brief Checks whether the bytes form exactly one well-formed UTF-8 character that can be typed.
     *
     * Rejects ill-formed sequences (see \c well_formed_length) and C0/C1 control characters.
     */
    [[nodiscard]] constexpr bool is_printable_char(const std::string_view bytes) noexcept
    {
        if (well_formed_length(bytes) != bytes.size() || bytes.empty()) {
            return false;
        }

        const auto lead = static_cast<unsigned char>(bytes[0]);

        if (1 == bytes.size()) {
            return (lead >= 0x20U) && (lead != 0x7FU);
        }

        // U+0080..U+009F are C1 controls
        return (0xC2U != lead) || (static_cast<unsigned char>(bytes[1]) >= 0xA0U);
    }

    /// Returns the start of the character that precedes the position.
    [[nodiscard]] inline std::size_t previous_char(const std::string_view text, std::size_t position) noexcept
    {
        while ((position > 0) && is_continuation(static_cast<unsigned char>(text[--position]))) {}

        return position;
    }

    /// Returns the position that follows the character at the position.
    [[nodiscard]] inline std::size_t next_char(const std::string_view text, std::size_t position) noexcept
    {
        if (position >= text.size()) {
            return text.size();
        }

        while ((++position < text.size()) && is_continuation(static_cast<unsigned char>(text[position]))) {}

        return position;
    }

    /// Returns the number of characters in the text (one terminal column each).
    [[nodiscard]] inline std::size_t char_count(const std::string_view text) noexcept
    {
        std::size_t count = 0;

        for (const auto byte : text) {
            if (!is_continuation(static_cast<unsigned char>(byte))) {
                ++count;
            }
        }

        return count;
    }

    /**
     * @brief Makes the text well-formed UTF-8.
     *
     * Every byte that does not start a well-formed sequence is replaced with U+FFFD, so the
     * result is always valid UTF-8 (e.g. safe to serialize as a JSON string).
     *
     * @param text The raw text.
     *
     * @return The well-formed text.
     */
    [[nodiscard]] inline std::string sanitize(const std::string_view text)
    {
        std::string result{};
        result.reserve(text.size());

        for (std::size_t position = 0; position < text.size();) {
            if (const auto length = well_formed_length(text.substr(position)); length > 0) {
                result.append(text, position, length);
                position += length;
            }
            else {
                result.append(replacement_character);
                ++position;
            }
        }

        return result;
    }
}
