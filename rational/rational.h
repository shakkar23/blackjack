#pragma once

#include <string>
#include <stdexcept>



template<typename IntType, typename BiggerIntType>
class RationalT {
public:
RationalT() = default;
    RationalT(IntType numerator, IntType denominator) : m_numerator(numerator), m_denominator(denominator)
    {
        if (m_denominator == 0) [[unlikely]] {
            throw std::invalid_argument("denominator cannot be 0");
        }
        reduce();
    }
    RationalT(IntType numerator, IntType denominator, bool s) : m_numerator(numerator), m_denominator(denominator)
    {
        if (m_denominator == 0) [[unlikely]] {
            throw std::invalid_argument("denominator cannot be 0");
        }
    }

    RationalT(IntType integer) : m_numerator(integer) {}

    RationalT(const std::string& num_str) : RationalT(parse(num_str)) {}

    RationalT(const std::pair<IntType, IntType>& parsed_pair) : RationalT(parsed_pair.first, parsed_pair.second) {}

    std::string toString() const;
    inline double toDouble() const {
        return double{m_numerator} / double{m_denominator};
    }

    
    RationalT operator+(const RationalT& other) const {
        using std::gcd;

        BiggerIntType lcm = static_cast<BiggerIntType>(m_denominator) / static_cast<BiggerIntType>(gcd(m_denominator, other.m_denominator)) * static_cast<BiggerIntType>(other.m_denominator);

        BiggerIntType new_numerator = (static_cast<BiggerIntType>(m_numerator) * (lcm/static_cast<BiggerIntType>(m_denominator))) + (static_cast<BiggerIntType>(other.m_numerator) * (lcm/static_cast<BiggerIntType>(other.m_denominator)));

        if (new_numerator > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max())) [[unlikely]] {
            throw std::overflow_error("Result numerator above IntType range.");
        } 
        if(new_numerator < static_cast<BiggerIntType>(std::numeric_limits<IntType>::min())) [[unlikely]] {
            throw std::underflow_error("Result numerator below IntType range");
        }

        if (lcm > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) || lcm < static_cast<BiggerIntType>(std::numeric_limits<IntType>::min())) [[unlikely]] {
            throw std::overflow_error("Result denominator out of IntType range.");
        }
        return RationalT(static_cast<IntType>(new_numerator), static_cast<IntType>(lcm), true);
    }

    RationalT operator-() const {
        if (m_numerator == std::numeric_limits<IntType>::min()) [[unlikely]] {
            throw std::overflow_error("Result numerator out of IntType range.");
        }
        return RationalT(-m_numerator, m_denominator, true);
    }

    RationalT operator-(const RationalT& other) const {
        return *this + (-other);
    }

    RationalT operator*(const RationalT& other) const {
        BiggerIntType mult_numerator = static_cast<BiggerIntType>(m_numerator) * static_cast<BiggerIntType>(other.m_numerator);
        BiggerIntType mult_denominator = static_cast<BiggerIntType>(m_denominator) * static_cast<BiggerIntType>(other.m_denominator);
        
        using std::gcd;
        auto g = gcd(mult_numerator,mult_denominator);

        mult_numerator /= g;
        mult_denominator /= g;

        if (mult_numerator > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) || mult_numerator < static_cast<BiggerIntType>(std::numeric_limits<IntType>::min())) [[unlikely]] {
            throw std::overflow_error("Result numerator out of IntType range.");
        }

        if (mult_denominator > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) ) [[unlikely]] {
            throw std::overflow_error("Result denominator out of IntType range.");
        }

        return RationalT(static_cast<IntType>(mult_numerator), static_cast<IntType>(mult_denominator), true);   
    }

    RationalT operator/(const RationalT& other) const {
        return *this * RationalT(other.m_denominator, other.m_numerator, true);
    }

    // RationalT& operator+=(const RationalT& other) {
    //     using std::gcd;
    //     BiggerIntType lcm = static_cast<BiggerIntType>(m_denominator) / static_cast<BiggerIntType>(gcd(m_denominator, other.m_denominator)) * static_cast<BiggerIntType>(other.m_denominator);

    //     BiggerIntType new_numerator = (static_cast<BiggerIntType>(m_numerator) * (lcm/static_cast<BiggerIntType>(m_denominator))) + (static_cast<BiggerIntType>(other.m_numerator) * (lcm/static_cast<BiggerIntType>(other.m_denominator)));

    //     if (new_numerator > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) || new_numerator < static_cast<BiggerIntType>(std::numeric_limits<IntType>::min())) [[unlikely]] {
    //         throw std::overflow_error("Result numerator out of IntType range.");
    //     } 

    //     if (lcm > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) || lcm < static_cast<BiggerIntType>(std::numeric_limits<IntType>::min())) [[unlikely]] {
    //         throw std::overflow_error("Result denominator out of IntType range.");
    //     }
    //     m_denominator = static_cast<IntType>(lcm);
    //     m_numerator = static_cast<IntType>(new_numerator);

        
    //     return *this;
    // }

    
RationalT& operator+=(const RationalT& other) {
    using std::gcd;
    BiggerIntType big_denom = static_cast<BiggerIntType>(m_denominator);
    BiggerIntType big_other_denom = static_cast<BiggerIntType>(other.m_denominator);
    
    BiggerIntType new_denominator = big_denom * big_other_denom;
    BiggerIntType new_numerator = (static_cast<BiggerIntType>(m_numerator)*big_other_denom + static_cast<BiggerIntType>(other.m_numerator)*big_denom);

    // (static_cast<BiggerIntType>(m_numerator) / static_cast<BiggerIntType>(m_denominator)) + 
    // (static_cast<BiggerIntType>(other.m_numerator) / static_cast<BiggerIntType>(other.m_denominator));
    constexpr auto int_type_max = static_cast<BiggerIntType>(std::numeric_limits<IntType>::max());
    constexpr auto int_type_min = static_cast<BiggerIntType>(std::numeric_limits<IntType>::min());
    if(
        (new_numerator > int_type_max || new_numerator < int_type_min) or 
        (new_denominator > int_type_max || new_denominator < int_type_min)
    ) [[unlikely]] {
        BiggerIntType lcm = gcd(new_denominator, new_numerator);
        new_denominator /= lcm;
        new_numerator  /= lcm;
    }
    if (new_numerator > int_type_max || new_numerator < int_type_min) [[unlikely]] {
        throw std::overflow_error("Result numerator out of IntType range.");
    } 

    if (new_denominator > int_type_max || new_denominator < int_type_min) [[unlikely]] {
        throw std::overflow_error("Result denominator out of IntType range.");
    }
    m_denominator = static_cast<IntType>(new_denominator);
    m_numerator = static_cast<IntType>(new_numerator);

    
    return *this;
}

    RationalT& operator-=(const RationalT& other) {
        *this += (-other);
        return *this;
    }

    RationalT& operator*=(const RationalT& other) {
        BiggerIntType mult_numerator = static_cast<BiggerIntType>(m_numerator) * static_cast<BiggerIntType>(other.m_numerator);
        BiggerIntType mult_denominator = static_cast<BiggerIntType>(m_denominator) * static_cast<BiggerIntType>(other.m_denominator);
        using std::gcd;
    
        auto g = gcd(mult_numerator,mult_denominator);

        mult_numerator /= g;
        mult_denominator /= g;

        if (mult_numerator > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) || mult_numerator < static_cast<BiggerIntType>(std::numeric_limits<IntType>::min())) [[unlikely]] {
            throw std::overflow_error("Result numerator out of IntType range.");
        }

        if (mult_denominator > static_cast<BiggerIntType>(std::numeric_limits<IntType>::max()) ) [[unlikely]] {
            throw std::overflow_error("Result denominator out of IntType range.");
        }

        m_denominator = static_cast<IntType>(mult_denominator);
        m_numerator = static_cast<IntType>(mult_numerator);

        // 0인 경우 분모를 1로 정규화
        // Englihsh: If 0, normalize the denominator to 1
        if (m_numerator == 0) {
            m_denominator = 1;
        }
        // a가 음수가 되어 뒤집힌 부호를 바로잡아야 한다.
        // English: Correct the inverted sign if the denominator is negative.
        if (m_denominator < 0) {
            m_numerator = -m_numerator;
            m_denominator = -m_denominator;
        }
        
        return *this;
    }

    RationalT& operator/=(const RationalT& other) {
        *this *= RationalT(other.m_denominator, other.m_numerator);
        return *this;
    }

    bool operator==(const RationalT& other) const {
        return (m_numerator == other.m_numerator) && (m_denominator == other.m_denominator);
    }

    bool operator!=(const RationalT& other) const {
        return !(*this == other);
    }

    bool operator<(const RationalT& other) const {
        // a/b < c/d    a*d < b*c
        BiggerIntType left = static_cast<BiggerIntType>(m_numerator) * static_cast<BiggerIntType>(other.m_denominator);
        BiggerIntType right = static_cast<BiggerIntType>(other.m_numerator) * static_cast<BiggerIntType>(m_denominator);
        return left < right;
    }

    bool operator>(const RationalT& other) const {
        return other < *this;
    }

    bool operator<=(const RationalT& other) const {
        return !(other < *this);
    }

    bool operator>=(const RationalT& other) const {
        return !(*this < other);
    }

    IntType m_numerator = 0;
    IntType m_denominator = 1;

    static std::pair<IntType, IntType> parse(const std::string& num_str);

    void reduce() {
        if (m_numerator == 0) {
            m_denominator = 1;
            return;
        }
        using std::gcd;

        IntType g = gcd(m_numerator, m_denominator);
        m_numerator /= g;
        m_denominator /= g;

        if (m_denominator < 0) {
            m_numerator = -m_numerator;
            m_denominator = -m_denominator;
        }
    }
};
template<typename IntType, typename BiggerIntType>
std::ostream& operator<<(std::ostream& os, const RationalT<IntType, BiggerIntType>& r) {
    return os << r.m_numerator << "/" << r.m_denominator;
}

template<typename IntType, typename BiggerIntType>
std::istream& operator>>(std::istream& os, RationalT<IntType, BiggerIntType>& r);

