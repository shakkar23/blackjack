//
// Created by Rene Windegger on 21/03/2025.
//

#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <climits>
#include <compare>
#include <cstddef>
#include <cstdint>
#ifndef bigint_DISABLE_IO
#include <iostream>
#endif
#include <memory>
#include <ranges>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "util.hpp"

namespace bigint {

    enum class BitWidth : std::size_t {};

    enum class Signedness : std::uint8_t {
        Signed,
        Unsigned
    };

    template<BitWidth bits, Signedness signedness, typename under_t = std::uint32_t, typename sunder_t = std::int32_t, typename underb_t = std::uint64_t, typename sunderb_t = std::int64_t>
    class bigint final {
    public:
        static constexpr std::size_t n_elements = std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t));
        static_assert(std::to_underlying(bits) % CHAR_BIT == 0, "bits must be a multiple of CHAR_BIT");
        std::array<under_t, n_elements> data_{};
        static constexpr under_t empty_under = 0;
        static constexpr under_t full_under = std::numeric_limits<under_t>::max();
        static constexpr under_t last_bit_under = under_t{1} << (sizeof(under_t) * CHAR_BIT - 1);
    public:
        [[nodiscard]] constexpr bigint() = default;

        template<std::integral T>
        [[nodiscard]] constexpr bigint(T const data) {
            static_assert(std::to_underlying(bits) / CHAR_BIT >= sizeof(T),
                          "Can't assign values with a larger bit count than the target type.");

            auto fill = under_t{empty_under};
            if constexpr (std::is_signed_v<T>) {
                fill = (data < empty_under ? full_under : empty_under);
            }
            data_.fill(fill);

            if constexpr (std::endian::native == std::endian::little) {
                std::array<under_t, sizeof(under_t) / sizeof(T)> temp = std::bit_cast<std::array<under_t, sizeof(under_t) / sizeof(T)>>(data);
                std::copy_n(temp.data(), temp.size(), data_.begin());
            } else {
                std::array<under_t, n_elements> temp = std::bit_cast<std::array<under_t, n_elements>>(data);
                std::copy_n(temp.data(), temp.size(), data_.end() - n_elements);
            }
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr bigint(bigint<other_bits, other_signedness> const &other) {
            // dw about this i just simply let it leak
            //static_assert(bits >= other_bits, "Can't assign values with a larger bit count than the target type.");

            auto fill = under_t{empty_under};
            if constexpr (other_signedness == Signedness::Signed) {
                fill = other < sunder_t{empty_under} ? full_under : empty_under;
            }
            data_.fill(fill);

            if constexpr (std::endian::native == std::endian::little) {
                for (auto const i: std::views::iota(0uz, std::min(other.data_.size(), data_.size()))) {
                    data_[i] = other.data_[i];
                }
            } else {
                for (auto const i: std::views::iota(0uz, other.data_.size())) {
                    data_[data_.size() - i - 1] = other.data_[other.data_.size() - i - 1];
                }
            }
        }

        [[nodiscard]] constexpr bigint(std::string_view const str) {
            if (str.length() > 2 and str[0] == '0') {
                switch (str[1]) {
                    case 'x':
                        init_from_string_base(str.substr(2), 16);
                        break;
                    case 'b':
                        init_from_string_base(str.substr(2), 2);
                        break;
                    default:
                        init_from_string_base(str.substr(1), 8);
                        break;
                }
            } else {
                if (str[0] == '-') {
                    if constexpr (signedness == Signedness::Unsigned) {
                        throw std::runtime_error("Cannot initialize an unsigned bigint23 with a negative value.");
                    } else {
                        init_from_string_base(str.substr(1), 10);
                        *this = -*this;
                    }
                } else {
                    init_from_string_base(str, 10);
                }
            }
        }

        template<std::size_t N>
        [[nodiscard]] constexpr bigint(char const (&data)[N]) : bigint{std::string_view{data, N - 1}} {
        }

        [[nodiscard]] constexpr bigint(std::string const &str) : bigint{std::string_view{str}} {
        }
        static constexpr bigint max() {
            bigint result;
            result.data_.fill(full_under);
            if constexpr (signedness == Signedness::Signed) {
                if constexpr (std::endian::native == std::endian::little) {
                    result.data_.back() &=  full_under ^ last_bit_under;
                } else {
                    result.data_.front() &= full_under ^ last_bit_under;
                }
            }
            return result;
        }
        static constexpr bigint min() {
            bigint result;

            if constexpr (signedness == Signedness::Unsigned) {
                result.data_.fill(empty_under);
            } else {
                result.data_.fill(empty_under);
                if constexpr (std::endian::native == std::endian::little) {
                    result.data_.back() = last_bit_under;
                } else {
                    result.data_.front() = last_bit_under;
                }
            }
            return result;
        }
        template<std::integral T>
        bigint constexpr &operator=(T const rhs) {
            this->~bigint();
            new(this) bigint(rhs);
            return *this;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        bigint constexpr &operator=(bigint<other_bits, other_signedness> const &rhs) {
            if (this != std::addressof(rhs)) {
                this->~bigint();
                new(this) bigint(rhs);
            }
            return *this;
        }

        bigint constexpr &operator=(std::string_view const str) {
            this->~bigint();
            new(this) bigint(str);
            return *this;
        }

        template<std::size_t N>
        bigint constexpr &operator=(char const (&rhs)[N]) {
            this->~bigint();
            new(this) bigint(rhs);
            return *this;
        }

        bigint constexpr &operator=(std::string const &rhs) {
            this->~bigint();
            new(this) bigint(rhs);
            return *this;
        }

        template<std::integral T>
        [[nodiscard]] constexpr std::strong_ordering operator<=>(T const other) const {
            static_assert(std::to_underlying(bits) / CHAR_BIT >= sizeof(T),
                          "Can't compare values with a larger bit count than the target type.");

            auto fill = under_t{0};
            if constexpr (std::is_signed_v<T>) {
                fill = (other < 0 ? full_under : 0);
            }

            std::array<under_t, std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t))> extended{};
            extended.fill(fill);

            if constexpr (std::endian::native == std::endian::little) {
                std::array<under_t, sizeof(under_t) / sizeof(T)> temp = std::bit_cast<std::array<under_t, sizeof(under_t) / sizeof(T)>>(other);
                std::copy_n(temp.data(), temp.size(), extended.begin());
                for (auto const i: std::views::reverse(std::views::iota(1uz, extended.size() + 1))) {
                    if constexpr (std::is_signed_v<T>) {
                        if (static_cast<sunder_t>(data_[i - 1]) < static_cast<sunder_t>(extended[i - 1])) {
                            return std::strong_ordering::less;
                        }
                        if (static_cast<sunder_t>(data_[i - 1]) > static_cast<sunder_t>(extended[i - 1])) {
                            return std::strong_ordering::greater;
                        }
                    } else {
                        if (data_[i - 1] < extended[i - 1]) {
                            return std::strong_ordering::less;
                        }
                        if (data_[i - 1] > extended[i - 1]) {
                            return std::strong_ordering::greater;
                        }
                    }
                }
            } else {
                std::array<under_t, sizeof(T)> temp = std::bit_cast<std::array<under_t, sizeof(T)>>(other);
                std::copy_n(temp.data(), temp.size(), extended.end() - sizeof(T));
                for (auto const i: std::views::iota(0uz, extended.size())) {
                    if constexpr (std::is_signed_v<T>) {
                        if (static_cast<sunder_t>(data_[i]) < static_cast<sunder_t>(extended[i])) {
                            return std::strong_ordering::less;
                        }
                        if (static_cast<sunder_t>(data_[i]) > static_cast<sunder_t>(extended[i])) {
                            return std::strong_ordering::greater;
                        }
                    } else {
                        if (data_[i] < extended[i]) {
                            return std::strong_ordering::less;
                        }
                        if (data_[i] > extended[i]) {
                            return std::strong_ordering::greater;
                        }
                    }
                }
            }

            return std::strong_ordering::equal;
        }

        template<std::integral T>
        [[nodiscard]] constexpr bool operator==(T const other) const {
            static_assert(std::to_underlying(bits) / CHAR_BIT >= sizeof(T),
                          "Can't compare values with a larger bit count than the target type.");
            if constexpr (std::is_signed_v<T> and signedness == Signedness::Unsigned) {
                if (other < 0) {
                    return false;
                }
            }

            auto fill = under_t{0};
            if constexpr (std::is_signed_v<T>) {
                fill = (other < 0 ? full_under : 0);
            }

            std::array<under_t, std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t))> extended{};
            extended.fill(fill);

            if constexpr (std::endian::native == std::endian::little) {
                std::array<under_t, sizeof(under_t) / sizeof(T)> temp = std::bit_cast<std::array<under_t, sizeof(under_t) / sizeof(T)>>(other);
                std::copy_n(temp.data(), temp.size(), extended.begin());
            } else {
                std::array<under_t, sizeof(T)> temp = std::bit_cast<std::array<under_t, sizeof(T)>>(other);
                std::copy_n(temp.data(), temp.size(), extended.begin() + (extended.size() - sizeof(T)));
            }

            return extended == data_;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr std::strong_ordering operator
        <=>(bigint<other_bits, other_signedness> const &other) const {
            static constexpr std::size_t lhs_size = std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t));
            static constexpr std::size_t rhs_size = std::to_underlying(other_bits) / (CHAR_BIT * sizeof(under_t));
            static constexpr std::size_t max_size = (lhs_size > rhs_size ? lhs_size : rhs_size);

            std::array<under_t, max_size> lhs_extended{};
            std::array<under_t, max_size> rhs_extended{};

            auto lhs_fill = under_t{0};
            if constexpr (signedness == Signedness::Signed) {
                if constexpr (std::endian::native == std::endian::little) {
                    if (data_[lhs_size - 1] & last_bit_under) {
                        lhs_fill = full_under;
                    }
                } else {
                    if (data_[0] & last_bit_under) {
                        lhs_fill = full_under;
                    }
                }
            }
            lhs_extended.fill(lhs_fill);

            auto rhs_fill = under_t{0};
            if constexpr (other_signedness == Signedness::Signed) {
                if constexpr (std::endian::native == std::endian::little) {
                    if (other.data_[rhs_size - 1] & last_bit_under) {
                        rhs_fill = full_under;
                    }
                } else {
                    if (other.data_[0] & last_bit_under) {
                        rhs_fill = full_under;
                    }
                }
            }
            rhs_extended.fill(rhs_fill);

            if constexpr (std::endian::native == std::endian::little) {
                std::copy(data_.begin(), data_.end(), lhs_extended.begin());
                std::copy(other.data_.begin(), other.data_.end(), rhs_extended.begin());
            } else {
                std::copy(data_.begin(), data_.end(), lhs_extended.begin() + (max_size - lhs_size));
                std::copy(other.data_.begin(), other.data_.end(), rhs_extended.begin() + (max_size - rhs_size));
            }

            if constexpr (std::endian::native == std::endian::little) {
                for (auto const i: std::views::reverse(std::views::iota(0uz, max_size))) {
                    std::strong_ordering value{std::strong_ordering::equal};
                    if (spaceship_check_index<max_size, other_signedness>(lhs_extended, rhs_extended, i, value)) {
                        return value;
                    }
                }
            } else {
                for (auto const i: std::views::iota(0u, max_size)) {
                    std::strong_ordering value{std::strong_ordering::equal};
                    if (spaceship_check_index<max_size, other_signedness>(lhs_extended, rhs_extended, i, value)) {
                        return value;
                    }
                }
            }

            return std::strong_ordering::equal;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr bool operator==(bigint<other_bits, other_signedness> const &other) const {
            if constexpr (bits < other_bits) {
                return other == *this;
            } else {
                static_assert(bits >= other_bits, "Can't compare values with a larger bit count than the target type.");
                if constexpr (other_signedness == Signedness::Signed and signedness == Signedness::Unsigned) {
                    if (other < sunder_t{0}) {
                        return false;
                    }
                }

                auto fill = under_t{0};
                if constexpr (other_signedness == Signedness::Signed) {
                    fill = other < sunder_t{0} ? full_under : 0;
                }

                std::array<under_t, std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t))> extended{};
                extended.fill(fill);

                if constexpr (std::endian::native == std::endian::little) {
                    std::copy_n(other.data_.begin(), other.data_.size(), extended.begin());
                } else {
                    std::copy_n(other.data_.begin(), other.data_.size(),
                                extended.begin() + (extended.size() - other.data_.size()));
                }
                return extended == data_;
            }
        }

        template<std::integral T>
        constexpr bigint &operator+=(T const other) {
            *this += bigint{other};
            return *this;
        }

        template<std::integral T>
        [[nodiscard]] constexpr bigint operator+(T const other) const {
            auto result = bigint{*this};
            result += other;
            return result;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        constexpr bigint &operator+=(bigint<other_bits, other_signedness> const &other) {
            static constexpr std::size_t this_size = std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t));
            static constexpr std::size_t other_size = std::to_underlying(other_bits) / (CHAR_BIT * sizeof(under_t));
            auto carry = underb_t{0};

            auto fill = under_t{0};
            if constexpr (other_signedness == Signedness::Signed) {
                if constexpr (std::endian::native == std::endian::little) {
                    if (other.data_[other_size - 1] & last_bit_under) {
                        fill = full_under;
                    }
                } else {
                    if (other.data_[0] & last_bit_under) {
                        fill = full_under;
                    }
                }
            }

            for (auto const i: std::views::iota(0uz, this_size)) {
                if constexpr (std::endian::native == std::endian::little) {
                    auto const other_byte = underb_t{i < other_size ? other.data_[i] : fill};
                    auto const sum = static_cast<underb_t>(
                        static_cast<underb_t>(data_[i]) + other_byte + carry);
                    data_[i] = static_cast<under_t>(sum & full_under);
                    carry = sum >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                } else {
                    auto const idx = std::size_t{this_size - 1 - i};
                    auto const other_byte = underb_t{i < other_size ? other.data_[other_size - 1 - i] : fill};
                    auto const sum = static_cast<underb_t>(
                        static_cast<underb_t>(data_[idx]) + other_byte + carry);
                    data_[idx] = static_cast<under_t>(sum & full_under);
                    carry = sum >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                }
            }
            return *this;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr bigint operator+(bigint<other_bits, other_signedness> const &other) const {
            auto result = bigint{*this};
            result += other;
            return result;
        }

        template<std::integral T>
        constexpr bigint &operator*=(T const other) {
            *this *= bigint{other};
            return *this;
        }

        template<std::integral T>
        [[nodiscard]] constexpr bigint operator*(T const other) const {
            auto result = bigint{*this};
            result *= other;
            return result;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        constexpr bigint &operator*=(bigint<other_bits, other_signedness> const &other) {
            auto negative_result = false;
            auto abs_this = bigint{*this};
            auto abs_other = bigint{other};

            if constexpr (signedness == Signedness::Signed) {
                if (*this < sunder_t{0}) {
                    negative_result = !negative_result;
                    abs_this = -abs_this;
                }
            }
            if constexpr (other_signedness == Signedness::Signed) {
                if (other < sunder_t{0}) {
                    negative_result = !negative_result;
                    abs_other = -abs_other;
                }
            }

            static constexpr auto n = std::size_t{std::to_underlying(bits) / (CHAR_BIT * sizeof(under_t))};
            static constexpr auto m = std::size_t{std::to_underlying(other_bits) / (CHAR_BIT * sizeof(under_t))};
            auto result = bigint{};

            for (auto const i: std::views::iota(0uz, n)) {
                if constexpr (std::endian::native == std::endian::little) {
                    auto carry = underb_t{0};
                    for (auto const j: std::views::iota(0uz, m)) {
                        if (i + j >= n) {
                            break;
                        }
                        auto product = underb_t{
                            static_cast<underb_t>(abs_this.data_[i]) *
                            static_cast<underb_t>(abs_other.data_[j])
                        };
                        product += static_cast<underb_t>(result.data_[i + j]) + carry;
                        result.data_[i + j] = static_cast<under_t>(product & full_under);
                        carry = static_cast<underb_t>(product >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT));
                    }
                    if (i + m < n) {
                        auto const sum = underb_t{static_cast<underb_t>(result.data_[i + m]) + carry};
                        result.data_[i + m] = static_cast<under_t>(sum & full_under);
                    }
                } else {
                    auto const idx1 = std::size_t{n - 1 - i};
                    auto carry = underb_t{0};
                    for (auto const j: std::views::iota(0uz, m)) {
                        if (i + j >= n) {
                            break;
                        }
                        auto const idx2 = std::size_t{n - 1 - j};
                        auto const result_idx = std::size_t{n - 1 - (i + j)};
                        auto product = underb_t{
                            static_cast<underb_t>(abs_this.data_[idx1]) *
                            static_cast<underb_t>(abs_other.data_[idx2])
                        };
                        product += static_cast<underb_t>(result.data_[result_idx]) + carry;
                        result.data_[result_idx] = static_cast<under_t>(product & full_under);
                        carry = static_cast<underb_t>(product >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT));
                    }
                    if (i + m < n) {
                        auto const result_idx = std::size_t{n - 1 - (i + m)};
                        auto const sum = underb_t{static_cast<underb_t>(result.data_[result_idx]) + carry};
                        result.data_[result_idx] = static_cast<under_t>(sum & full_under);
                    }
                }
            }
            if constexpr (signedness == Signedness::Signed) {
                if (negative_result) {
                    result = -result;
                }
            }
            *this = result;
            return *this;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr bigint operator*(bigint<other_bits, other_signedness> const &other) const {
            auto result = bigint{*this};
            result *= other;
            return result;
        }

        template<std::integral T>
        constexpr bigint &operator-=(T const other) {
            *this -= bigint{other};
            return *this;
        }

        template<std::integral T>
        [[nodiscard]] constexpr bigint operator-(T const other) const {
            auto result = bigint{*this};
            result -= other;
            return result;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        constexpr bigint &operator-=(bigint<other_bits, other_signedness> const &other) {
            static constexpr auto other_size = std::size_t{std::to_underlying(other_bits) / (CHAR_BIT * sizeof(under_t))};

            auto fill = under_t{0};
            if constexpr (other_signedness == Signedness::Signed and other_size <= n_elements) {
                if constexpr (std::endian::native == std::endian::little) {
                    if (other.data_[other_size - 1] & last_bit_under) {
                        fill = full_under;
                    }
                } else {
                    if (other.data_[0] & last_bit_under) {
                        fill = full_under;
                    }
                }
            }

            underb_t borrow = 0;
            static_for<n_elements>([&](auto i) {
                if constexpr (std::endian::native == std::endian::little) {
                    auto const other_byte = underb_t{i < other_size ? other.data_[i] : fill};
                    auto diff = static_cast<sunderb_t>(
                        static_cast<sunderb_t>(data_[i]) - static_cast<sunderb_t>(other_byte) - borrow
                    );
                    if (diff < 0) {
                        diff += sunderb_t{std::numeric_limits<under_t>::max()}+1;
                        borrow = 1;
                    } else {
                        borrow = 0;
                    }
                    data_[i] = static_cast<under_t>(diff);
                } else {
                    auto idx = std::size_t{n_elements - 1 - i};
                    auto const other_byte = underb_t{i < other_size ? other.data_[other_size - 1 - i] : fill};
                    auto diff = static_cast<sunderb_t>(
                        static_cast<sunderb_t>(data_[idx]) - static_cast<sunderb_t>(other_byte) - borrow
                    );
                    if (diff < 0) {
                        diff += sunderb_t{std::numeric_limits<under_t>::max()}+1;
                        borrow = 1;
                    } else {
                        borrow = 0;
                    }
                    data_[idx] = static_cast<under_t>(diff);
                }
            });
            return *this;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr bigint operator-(bigint<other_bits, other_signedness> const &other) const {
            auto result = bigint{*this};
            result -= other;
            return result;
        }

        template<std::integral T>
        constexpr bigint &operator/=(T const other) {
            *this /= bigint{other};
            return *this;
        }

        template<std::integral T>
        [[nodiscard]] constexpr bigint operator/(T const other) const {
            auto result = bigint{*this};
            result /= other;
            return result;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        constexpr bigint &operator/=(bigint<other_bits, other_signedness> const &other) {
            if (other == sunder_t{0}) {
                throw std::overflow_error("Division by zero");
            }

            auto quotient = bigint{};
            auto remainder = bigint{};
            static constexpr auto total_bits = std::to_underlying(bits);

            for (auto const i: std::views::reverse(std::views::iota(0uz, total_bits))) {
                remainder <<= sunder_t{1};
                if (this->get_bit(i)) {
                    remainder += sunder_t{1};
                }
                if (remainder >= other) {
                    remainder -= other;
                    quotient.set_bit(i, true);
                }
            }
            *this = quotient;
            return *this;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        [[nodiscard]] constexpr bigint operator/(bigint<other_bits, other_signedness> const &other) const {
            auto result = bigint{*this};
            result /= other;
            return result;
        }

        template<std::integral T>
        constexpr bigint &operator%=(T const other) {
            *this %= bigint{other};
            return *this;
        }

        template<std::integral T>
        [[nodiscard]] constexpr bigint operator%(T const other) const {
            auto result = bigint{*this};
            result %= other;
            return result;
        }

        template<BitWidth other_bits, Signedness other_signedness>
        constexpr bigint &operator%=(bigint<other_bits, other_signedness> const &other) {
            if (other == sunder_t{0}) {
                throw std::overflow_error("Division by zero");
            }

            auto remainder = bigint{};
            static constexpr auto total_bits = std::to_underlying(bits);

            for (auto const i: std::views::reverse(std::views::iota(0uz, total_bits))) {
                remainder <<= sunder_t{1};
                if (this->get_bit(i)) {
                    remainder += sunder_t{1};
                }

                if (remainder >= other) {
                    remainder -= other;
                }
            }
            *this = remainder;
            return *this;
        }

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        [[nodiscard]] constexpr bigint operator%(bigint<other_bits, other_is_signed,other_under_t,other_sunder_t,other_underb_t,other_sunderb_t> const &other) const {
            auto result = bigint{*this};
            result %= other;
            return result;
        }

        constexpr bigint &operator<<=(std::size_t const shift) {
            if (shift == 0) {
                return *this;
            }

            auto const byte_shift = std::size_t{shift / (CHAR_BIT * sizeof(under_t))};
            auto const bit_shift = std::size_t{shift % (CHAR_BIT * sizeof(under_t))};
            auto result = std::array<under_t, n_elements>{};

            for (auto const i: std::views::iota(0uz, n_elements)) {
                if constexpr (std::endian::native == std::endian::little) {
                    if (i + byte_shift < n_elements) {
                        result[i + byte_shift] = data_[i];
                    }
                } else {
                    if (i >= byte_shift) {
                        result[i - byte_shift] = data_[i];
                    }
                }
            }

            if constexpr (std::endian::native == std::endian::little) {
                auto carry = underb_t{0};
                static_for<n_elements>([&](auto i) {
                    auto const temp = static_cast<underb_t>(
                        (static_cast<underb_t>(result[i]) << bit_shift) | carry);
                    result[i] = static_cast<under_t>(temp & full_under);
                    carry = temp >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                });
            } else {
                auto carry = underb_t{0};
                for (auto const i: std::views::reverse(std::views::iota(0uz, n_elements))) {
                    auto const temp = static_cast<underb_t>(
                        (static_cast<underb_t>(result[i]) << bit_shift) | carry);
                    result[i] = static_cast<under_t>(temp & full_under);
                    carry = temp >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                }
            }

            data_ = result;
            return *this;
        }

        [[nodiscard]] constexpr bigint operator<<(std::size_t const shift) const {
            auto result = bigint{*this};
            result <<= shift;
            return result;
        }

        constexpr bigint &operator>>=(std::size_t const shift) {
            if (shift == 0) {
                return *this;
            }
            {
                auto used_els = this->data_ | std::views::transform([](auto el){return el != 0;});
                int total_used_els = std::accumulate(used_els.begin(), used_els.end(), 0);

                if(total_used_els == 1) {
                    if constexpr (std::endian::native == std::endian::little) {
                        this->data_.front() >>= shift;
                    } else {
                        this->data_.back() >>= shift;
                    }
                    return *this;
                }

            }

            auto fill = under_t{0};
            if constexpr (signedness == Signedness::Signed) {
                if constexpr (std::endian::native == std::endian::little) {
                    if (data_[n_elements - 1] & last_bit_under) {
                        fill = full_under;
                    }
                } else {
                    if (data_[0] & last_bit_under) {
                        fill = full_under;
                    }
                }
            }

            if (shift >= std::to_underlying(bits)) {
                data_.fill(fill);
                return *this;
            }

            auto const byte_shift = std::size_t{shift / (CHAR_BIT * sizeof(under_t))};
            auto const bit_shift = std::size_t{shift % (CHAR_BIT / sizeof(under_t))};
            auto result = std::array<under_t, n_elements>{};

            static_for<n_elements>([&](auto i) {
                if constexpr (std::endian::native == std::endian::little) {
                    auto const lower = (i + byte_shift < n_elements) ? data_[i + byte_shift] : fill;
                    auto const upper = (i + byte_shift + 1 < n_elements) ? data_[i + byte_shift + 1] : fill;
                    if (bit_shift == 0) {
                        result[i] = lower;
                    } else {
                        result[i] = static_cast<under_t>((lower >> bit_shift) | (upper << ((sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT) - bit_shift)));
                    }
                } else {
                    auto const src = static_cast<int>(i) - static_cast<int>(byte_shift);
                    auto const lower = (src >= 0 and static_cast<std::size_t>(src) < n_elements) ? data_[src] : fill;
                    auto const src2 = src - 1;
                    auto const higher = (src2 >= 0 and static_cast<std::size_t>(src2) < n_elements) ? data_[src2] : fill;
                    if (bit_shift == 0) {
                        result[i] = lower;
                    } else {
                        result[i] = static_cast<under_t>((lower >> bit_shift) | (higher << ((sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT) - bit_shift)));
                    }
                }
            });

            data_ = result;
            return *this;
        }

        [[nodiscard]] constexpr bigint operator>>(std::size_t const shift) const {
            auto result = bigint{*this};
            result >>= shift;
            return result;
        }

        [[nodiscard]] constexpr bigint operator+() const {
            return *this;
        }

        [[nodiscard]] constexpr bigint operator-() const {
            auto min_value = bigint{};
            if constexpr (std::endian::native == std::endian::little) {
                min_value.data_.back() = last_bit_under;
            } else {
                min_value.data_.front() = last_bit_under;
            }

            if (*this == min_value) {
                throw std::overflow_error("Negation overflow: minimum value cannot be negated");
            }

            auto result = ~*this;
            result += static_cast<sunder_t>(1);
            return result;
        }

        constexpr bigint &operator++() {
            *this += 1;
            return *this;
        }

        constexpr bigint operator++(int) {
            auto result = bigint{*this};
            ++*this;
            return result;
        }

        constexpr bigint &operator--() {
            *this -= 1;
            return *this;
        }

        constexpr bigint operator--(int) {
            auto result = bigint{*this};
            --*this;
            return result;
        }

        [[nodiscard]] constexpr bigint operator&(bigint const &other) const {
            auto result = bigint{*this};
            result &= other;
            return result;
        }

        constexpr bigint &operator&=(bigint const &other) {
            static_for<n_elements>(
                [&](auto i){
                    data_[i] &= other.data_[i];
                }
            );
            return *this;
        }

        [[nodiscard]] constexpr bigint operator|(bigint const &other) const {
            auto result = bigint{*this};
            result |= other;
            return result;
        }

        constexpr bigint &operator|=(bigint const &other) {
            for (auto const i: std::views::iota(0uz, data_.size())) {
                data_[i] |= other.data_[i];
            }
            return *this;
        }

        [[nodiscard]] constexpr bigint operator^(bigint const &other) const {
            auto result = bigint{*this};
            result ^= other;
            return result;
        }

        constexpr bigint &operator^=(bigint const &other) {
            for (auto const i: std::views::iota(0uz, data_.size())) {
                data_[i] ^= other.data_[i];
            }
            return *this;
        }

        [[nodiscard]] constexpr bigint operator~() const {
            auto result = bigint{*this};
            for (auto &byte: result.data_) {
                byte = ~byte;
            }
            return result;
        }

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend class bigint;

#ifndef bigint_DISABLE_IO
        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend constexpr std::ostream &print_hex(std::ostream &, bigint<other_bits, other_is_signed> const &, bool);

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend constexpr std::ostream &print_oct(std::ostream &, bigint<other_bits, other_is_signed> const &);

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend constexpr std::ostream &print_dec(std::ostream &, bigint<other_bits, other_is_signed> const &);

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend constexpr std::ostream &operator<<(std::ostream &, bigint<other_bits, other_is_signed> const &);

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend constexpr std::istream &operator>>(std::istream &, bigint<other_bits, other_is_signed> &);
#endif

        template<BitWidth other_bits, Signedness other_is_signed, typename other_under_t, typename other_sunder_t, typename other_underb_t, typename other_sunderb_t>
        friend constexpr bigint<other_bits, other_is_signed> byteswap(bigint<other_bits, other_is_signed> const &);

    private:
        [[nodiscard]] constexpr bool get_bit(std::size_t const pos) const {
            auto const byte_index = std::size_t{pos / (CHAR_BIT * sizeof(under_t))};
            auto const bit_index = std::size_t{pos % (CHAR_BIT * sizeof(under_t))};
            if constexpr (std::endian::native == std::endian::little) {
                return (data_[byte_index] >> bit_index) & 1;
            } else {
                auto const index = std::size_t{data_.size() - 1 - byte_index};
                return (data_[index] >> bit_index) & 1;
            }
        }

        constexpr void set_bit(std::size_t const pos, bool const value) {
            auto const byte_index = std::size_t{pos / (CHAR_BIT * sizeof(under_t))};
            auto const bit_index = std::size_t{pos % (CHAR_BIT * sizeof(under_t))};
            if constexpr (std::endian::native == std::endian::little) {
                if (value) {
                    data_[byte_index] |= static_cast<under_t>(1U << bit_index);
                } else {
                    data_[byte_index] &= static_cast<under_t>(~(1U << bit_index));
                }
            } else {
                auto const index = std::size_t{data_.size() - 1 - byte_index};
                if (value) {
                    data_[index] |= static_cast<under_t>(1U << bit_index);
                } else {
                    data_[index] &= static_cast<under_t>(~(1U << bit_index));
                }
            }
        }

        constexpr void multiply_by(std::uint32_t const multiplier) {
            auto carry = std::uint32_t{0};
            if constexpr (std::endian::native == std::endian::little) {
                for (auto const i: std::views::iota(0uz, data_.size())) {
                    auto const prod = std::uint32_t{static_cast<std::uint32_t>(data_[i]) * multiplier + carry};
                    data_[i] = static_cast<under_t>(prod & full_under);
                    carry = prod >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                }
            } else {
                for (auto const i: std::views::reverse(std::views::iota(1uz, data_.size() + 1))) {
                    auto const idx = std::size_t{i - 1};
                    auto const prod = std::uint32_t{static_cast<std::uint32_t>(data_[idx]) * multiplier + carry};
                    data_[idx] = static_cast<under_t>(prod & full_under);
                    carry = prod >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                }
            }
            if (carry != 0) {
                throw std::overflow_error("Overflow during multiplication");
            }
        }

        constexpr void add_value(under_t const value) {
            auto carry = underb_t{value};
            if constexpr (std::endian::native == std::endian::little) {
                for (auto i = 0uz; i < data_.size() and carry; ++i) {
                    auto const sum = static_cast<underb_t>(static_cast<underb_t>(data_[i]) + carry);
                    data_[i] = static_cast<under_t>(sum & full_under);
                    carry = sum >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                }
            } else {
                for (auto i = data_.size(); i > 0uz and carry; --i) {
                    auto const idx = std::size_t{i - 1};
                    auto const sum = static_cast<underb_t>(static_cast<underb_t>(data_[idx]) + carry);
                    data_[idx] = static_cast<under_t>(sum & full_under);
                    carry = sum >> (sizeof(underb_t) * CHAR_BIT - sizeof(under_t) * CHAR_BIT);
                }
            }
            if (carry != 0) {
                throw std::overflow_error("Overflow during addition");
            }
        }

        constexpr void init_from_string_base(std::string_view const str, std::uint32_t const base) {
            data_.fill(0);
            for (auto const c: str) {
                if (c == '\'' or c == ' ') {
                    continue;
                }
                under_t digit = 0;
                if (c >= '0' and c <= '9') {
                    digit = static_cast<under_t>(c - '0');
                } else if (c >= 'a' and c <= 'f') {
                    digit = static_cast<under_t>(10 + (c - 'a'));
                } else if (c >= 'A' and c <= 'F') {
                    digit = static_cast<under_t>(10 + (c - 'A'));
                } else {
                    throw std::runtime_error("Invalid digit in input string.");
                }
                if (digit >= base) {
                    throw std::runtime_error("Digit out of range for base.");
                }
                multiply_by(base);
                add_value(digit);
            }
        }

        template<std::size_t max_size, Signedness other_signedness>
        constexpr bool spaceship_check_index(std::array<under_t, max_size> lhs_extended,
                                             std::array<under_t, max_size> rhs_extended,
                                             std::size_t const i, std::strong_ordering &value) const {
            if constexpr (signedness == Signedness::Unsigned and other_signedness == Signedness::Unsigned) {
                auto const a = lhs_extended[i];
                auto const b = rhs_extended[i];
                if (a < b) {
                    value = std::strong_ordering::less;
                    return true;
                }
                if (a > b) {
                    value = std::strong_ordering::greater;
                    return true;
                }
            } else if constexpr (signedness == Signedness::Unsigned and signedness == Signedness::Signed) {
                auto const a = lhs_extended[i];
                auto const b = static_cast<sunder_t>(rhs_extended[i]);
                if (a < b) {
                    value = std::strong_ordering::less;
                    return true;
                }
                if (a > b) {
                    value = std::strong_ordering::greater;
                    return true;
                }
            } else if constexpr (signedness == Signedness::Signed and other_signedness == Signedness::Unsigned) {
                auto const a = static_cast<sunder_t>(lhs_extended[i]);
                auto const b = rhs_extended[i];
                if (a < b) {
                    value = std::strong_ordering::less;
                    return true;
                }
                if (a > b) {
                    value = std::strong_ordering::greater;
                    return true;
                }
            } else {
                auto const a = static_cast<sunder_t>(lhs_extended[i]);
                auto const b = static_cast<sunder_t>(rhs_extended[i]);
                if (a < b) {
                    value = std::strong_ordering::less;
                    return true;
                }
                if (a > b) {
                    value = std::strong_ordering::greater;
                    return true;
                }
            }
            return false;
        }
    };

#ifndef bigint_DISABLE_IO

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr std::ostream &print_hex(std::ostream &os, bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> const &data, bool const use_uppercase) {
        auto const &buf = data.data_;

        if constexpr (std::endian::native == std::endian::little) {
            auto start = buf.size();
            while (start > 1 and buf[start - 1] == 0) {
                --start;
            }
            for (auto const i: std::views::reverse(std::views::iota(0uz, start))) {
                auto local = std::array<char, 3>{};
                std::snprintf(
                    local.data(),
                    local.size(),
                    use_uppercase ? "%02X" : "%02x",
                    buf[i]
                );
                os.write(local.data(), local.size() - 1);
            }
        } else {
            auto start = 0uz;
            while (start < buf.size() - 1 and buf[start] == 0) {
                ++start;
            }
            for (auto const i: std::views::iota(start, buf.size())) {
                auto local = std::array<char, 3>{};
                std::snprintf(
                    local.data(),
                    local.size(),
                    use_uppercase ? "%02X" : "%02x",
                    buf[i]
                );
                os.write(local.data(), local.size() - 1);
            }
        }

        return os;
    }

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr std::ostream &print_oct(std::ostream &os, bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> const &data) {
        auto temp = data;

        if (temp == sunder_t{0}) {
            os.put('0');
            return os;
        }

        constexpr auto max_oct_digits = std::size_t{(std::to_underlying(bits) / 3) + 2};
        auto buffer = std::array<char, max_oct_digits>{};
        auto pos = buffer.end();

        while (temp != sunder_t{0}) {
            auto r = temp % sunder_t{8};
            auto digit = under_t{0};
            if constexpr (std::endian::native == std::endian::little) {
                digit = r.data_[0];
            } else {
                digit = r.data_[r.data_.size() - 1];
            }
            *--pos = static_cast<char>('0' + digit);
            temp /= sunder_t{8};
        }

        auto const length = static_cast<std::streamsize>(buffer.end() - pos);
        os.write(std::to_address(pos), length);
        return os;
    }

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr std::ostream &print_dec(std::ostream &os, bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> const &data) {
        auto temp = data;

        if (temp == sunder_t{0}) {
            os.put('0');
            return os;
        }

        auto negative = false;
        if constexpr (is_signed == Signedness::Signed) {
            if (temp < sunder_t{0}) {
                negative = true;
                temp = -temp;
            }
        }

        constexpr auto max_dec_digits = std::size_t{static_cast<std::size_t>(std::to_underlying(bits) * 0.3010299957) + 3}; //std::log10(2)
        auto buffer = std::array<char, max_dec_digits>{};
        auto pos = buffer.end();

        while (temp != sunder_t{0}) {
            auto r = temp % sunder_t{10};
            auto digit = under_t{0};
            if constexpr (std::endian::native == std::endian::little) {
                digit = r.data_[0];
            } else {
                digit = r.data_[r.data_.size() - 1];
            }
            *--pos = static_cast<char>('0' + digit);
            temp /= sunder_t{10};
        }

        if (negative) {
            os.put('-');
        }

        auto const length = static_cast<std::streamsize>(buffer.end() - pos);
        os.write(std::to_address(pos), length);
        return os;
    }

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr std::ostream &operator<<(std::ostream &os, bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> const &data) {
        auto const flags = os.flags();
        auto const base_flag = flags & std::ios_base::basefield;
        auto const use_uppercase = (flags & std::ios_base::uppercase) != 0;

        switch (base_flag) {
            case std::ios_base::hex:
                print_hex(os, data, use_uppercase);
                break;
            case std::ios_base::oct:
                print_oct(os, data);
                break;
            case std::ios_base::dec:
            default:
                print_dec(os, data);
                break;
        }

        return os;
    }

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr std::istream &operator>>(std::istream &is, bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> &data) {
        auto token = std::string{};
        if (!(is >> token)) {
            return is;
        }

        auto const flags = is.flags();
        auto const base_flag = flags & std::ios_base::basefield;
        auto base = under_t{10};
        if (base_flag == std::ios_base::hex) {
            base = 16;
        } else if (base_flag == std::ios_base::oct) {
            base = 8;
        }
        try {
            if (base != 10) {
                if (!token.empty() and token[0] == '-') {
                    throw std::runtime_error("Negative sign not allowed for non-decimal input");
                }
                data = bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t>();
                data.init_from_string_base(token, base);
            } else {
                data = token;
            }
        } catch (std::exception const &) {
            is.setstate(std::ios::failbit);
        }
        return is;
    }
#endif

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> byteswap(bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> const &data) {
        auto result = bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t>{data};
        std::ranges::reverse(result.data_);
        return result;
    }

    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> abs(bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> const &data) {
        if constexpr (is_signed == Signedness::Unsigned) {
            return data;
        } else {
            auto result = bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t>{data};
            if (result < static_cast<sunder_t>(0)) {
                result = -result;
            }
            return result;
        }
    }
    template<BitWidth bits, Signedness is_signed, typename under_t, typename sunder_t, typename underb_t, typename sunderb_t>
    constexpr bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> gcd(bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> a, bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t> b) {
        // GCD(0, b) == b; GCD(a, 0) == a
        if (a == 0) return b;
        if (b == 0) return a;
        {
            auto ac = a;
            if(a < 0)
                ac = -a;
            auto bc = b;
            if(b < 0)
                bc = -b;
            auto a_used_els = ac.data_ | std::views::transform([](auto el){return el != 0;});
            int a_total_used_els = std::accumulate(a_used_els.begin(), a_used_els.end(), 0);

            auto b_used_els = bc.data_ | std::views::transform([](auto el){return el != 0;});
            int b_total_used_els = std::accumulate(b_used_els.begin(), b_used_els.end(), 0);
            if(a_total_used_els == 1 and b_total_used_els == 1) {
                if constexpr (std::endian::native == std::endian::little) {
                    return bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t>{std::gcd(ac.data_.front(), bc.data_.front())};
                } else {
                    return bigint<bits, is_signed,under_t,sunder_t,underb_t,sunderb_t>{std::gcd(ac.data_.back(), bc.data_.back())};
                }
            }

        }

        // Find the greatest power of 2 that divides both a and b
        // This is the 'common factor' we will multiply back at the end
        int shift = 0;
        while ((a | b).data_[0] & 1 == 0) {
            a >>= 1;
            b >>= 1;
            shift++;
        }

        // Ensure a is odd to start the loop
        while (a.data_[0] & 1 == 0) 
            a >>= 1;

        do {
            // Remove all factors of 2 from b (they aren't common)
            while (b.data_[0] & 1 == 0) 
                b >>= 1;

            // Now a and b are both odd. Swap if necessary so a <= b
            // then set b = b - a (which makes b even)
            if (a > b) {
                std::swap(a,b);
            }
            
            b -= a;
        } while (b != 0);

        // Restore the common factors of 2
        return a << shift;
    }
}