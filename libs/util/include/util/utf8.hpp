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

/// UTF-8 validation helpers for text that crosses a trust boundary (engine output, network input).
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
