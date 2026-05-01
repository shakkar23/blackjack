#pragma once

#include <string>
#include <stdexcept>


template <typename T>
T binary_gcd(T a, T b) {
    // GCD(0, b) == b; GCD(a, 0) == a
    if (a == 0) return b;
    if (b == 0) return a;

    // Find the greatest power of 2 that divides both a and b
    // This is the 'common factor' we will multiply back at the end
    int shift = 0;
    while (((a | b) & 1) == 0) {
        a >>= 1;
        b >>= 1;
        shift++;
    }

    // Ensure a is odd to start the loop
    while ((a & 1) == 0) a >>= 1;

    do {
        // Remove all factors of 2 from b (they aren't common)
        while ((b & 1) == 0) b >>= 1;

        // Now a and b are both odd. Swap if necessary so a <= b
        // then set b = b - a (which makes b even)
        if (a > b) {
            T temp = a;
            a = b;
            b = temp;
        }
        
        b -= a;
    } while (b != 0);

    // Restore the common factors of 2
    return a << shift;
}

template<typename IntType, typename BiggerIntType>
class RationalT {
public:
RationalT() = default;
    RationalT(IntType numerator, IntType denominator) : m_numerator(numerator), m_denominator(denominator)
    {
        if (m_denominator == 0) {
            throw std::invalid_argument("denominator cannot be 0");
        }
        reduce();
    }

    RationalT(IntType integer) : m_numerator(integer) {}

    RationalT(const std::string& num_str) : RationalT(parse(num_str)) {}

    RationalT(const std::pair<IntType, IntType>& parsed_pair) : RationalT(parsed_pair.first, parsed_pair.second) {}

    std::string toString() const;
    double toDouble() const;

    
    RationalT operator+(const RationalT& other) const {
        BiggerIntType lcm = static_cast<BiggerIntType>(m_denominator) / binary_gcd(m_denominator, other.m_denominator) * other.m_denominator;

        BiggerIntType new_numerator = (static_cast<BiggerIntType>(m_numerator) * (lcm/m_denominator)) + (static_cast<BiggerIntType>(other.m_numerator) * (lcm/other.m_denominator));

        if (new_numerator > LLONG_MAX || new_numerator < LLONG_MIN) {
            throw std::overflow_error("Result numerator out of IntType range.");
        } 

        if (lcm > LLONG_MAX || lcm < LLONG_MIN) {
            throw std::overflow_error("Result denominator out of IntType range.");
        }
        return RationalT(static_cast<IntType>(new_numerator), static_cast<IntType>(lcm));
    }

    RationalT operator-() const {
        if (m_numerator == LLONG_MIN) {
            throw std::overflow_error("Result numerator out of IntType range.");
        }
        return RationalT(-m_numerator, m_denominator);
    }

    RationalT operator-(const RationalT& other) const {
        return *this + (-other);
    }

    RationalT operator*(const RationalT& other) const {
        BiggerIntType mult_numerator = static_cast<BiggerIntType>(m_numerator) * other.m_numerator;
        BiggerIntType mult_denominator = static_cast<BiggerIntType>(m_denominator) * other.m_denominator;
    
        BiggerIntType a = mult_numerator;
        BiggerIntType b = mult_denominator;

        while(b != 0) {
            a %= b;
            std::swap(a, b);
        } // 유클리드 호제법, a 의 최종값이 gcd

        mult_numerator /= a;
        mult_denominator /= a;

        if (mult_numerator > LLONG_MAX || mult_numerator < LLONG_MIN) {
            throw std::overflow_error("Result numerator out of IntType range.");
        }

        if (mult_denominator > LLONG_MAX ) {
            throw std::overflow_error("Result denominator out of IntType range.");
        }

        return RationalT(static_cast<IntType>(mult_numerator), static_cast<IntType>(mult_denominator));   
    }

    RationalT operator/(const RationalT& other) const {
        return *this * RationalT(other.m_denominator, other.m_numerator);
    }

    RationalT& operator+=(const RationalT& other) {
        BiggerIntType lcm = static_cast<BiggerIntType>(m_denominator) / binary_gcd(m_denominator, other.m_denominator) * other.m_denominator;

        BiggerIntType new_numerator = (static_cast<BiggerIntType>(m_numerator) * (lcm/m_denominator)) + (static_cast<BiggerIntType>(other.m_numerator) * (lcm/other.m_denominator));

        if (new_numerator > LLONG_MAX || new_numerator < LLONG_MIN) {
            throw std::overflow_error("Result numerator out of IntType range.");
        } 

        if (lcm > LLONG_MAX || lcm < LLONG_MIN) {
            throw std::overflow_error("Result denominator out of IntType range.");
        }
        m_denominator = static_cast<IntType>(lcm);
        m_numerator = static_cast<IntType>(new_numerator);

        reduce();
        
        return *this;
    }

    RationalT& operator-=(const RationalT& other) {
        *this += (-other);
        return *this;
    }

    RationalT& operator*=(const RationalT& other) {
        BiggerIntType mult_numerator = static_cast<BiggerIntType>(m_numerator) * other.m_numerator;
        BiggerIntType mult_denominator = static_cast<BiggerIntType>(m_denominator) * other.m_denominator;
    
        BiggerIntType a = mult_numerator;
        BiggerIntType b = mult_denominator;

        while(b != 0) {
            a %= b;
            std::swap(a, b);
        } // 유클리드 호제법, a 의 최종값이 gcd

        mult_numerator /= a;
        mult_denominator /= a;

        if (mult_numerator > LLONG_MAX || mult_numerator < LLONG_MIN) {
            throw std::overflow_error("Result numerator out of IntType range.");
        }

        if (mult_denominator > LLONG_MAX ) {
            throw std::overflow_error("Result denominator out of IntType range.");
        }

        m_denominator = static_cast<IntType>(mult_denominator);
        m_numerator = static_cast<IntType>(mult_numerator);

        // 0인 경우 분모를 1로 정규화
        if (m_numerator == 0) {
            m_denominator = 1;
        }
        // a가 음수가 되어 뒤집힌 부호를 바로잡아야 한다.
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
    BiggerIntType left = static_cast<BiggerIntType>(m_numerator) * other.m_denominator;
    BiggerIntType right = static_cast<BiggerIntType>(other.m_numerator) * m_denominator;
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

        IntType gcd = binary_gcd(m_numerator, m_denominator);
        m_numerator /= gcd;
        m_denominator /= gcd;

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

