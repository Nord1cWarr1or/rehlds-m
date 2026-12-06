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

/// Minimal UTF-8 helpers for the console input line, which stores its text as UTF-8 bytes.
namespace View::utf8 {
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
     * @brief Checks whether the bytes form exactly one well-formed UTF-8 character that can be typed.
     *
     * Rejects overlong forms, UTF-16 surrogates, code points above U+10FFFF and C0/C1 control characters.
     */
    [[nodiscard]] constexpr bool is_printable_char(const std::string_view bytes) noexcept
    {
        if (bytes.empty()) {
            return false;
        }

        const auto lead = static_cast<unsigned char>(bytes[0]);
        const auto length = sequence_length(lead);

        if ((0 == length) || (length != bytes.size())) {
            return false;
        }

        if (1 == length) {
            return (lead >= 0x20U) && (lead != 0x7FU);
        }

        for (std::size_t i = 1; i < length; ++i) {
            if (!is_continuation(static_cast<unsigned char>(bytes[i]))) {
                return false;
            }
        }

        // The second byte range is restricted for some leads (Unicode Table 3-7)
        const auto second = static_cast<unsigned char>(bytes[1]);

        switch (lead) {
            case 0xC2U: return second >= 0xA0U; // U+0080..U+009F are C1 controls
            case 0xE0U: return second >= 0xA0U; // overlong
            case 0xEDU: return second <= 0x9FU; // surrogates
            case 0xF0U: return second >= 0x90U; // overlong
            case 0xF4U: return second <= 0x8FU; // above U+10FFFF
            default: return true;
        }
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
}
