

#ifndef CITU_RUNTIME_H
#define CITU_RUNTIME_H

#include <string>

struct Value {
    std::string type;     // adad, ashariya, harf, lafz, sachai ("" = not set yet)
    long long i;          // used when type is adad
    double f;             // used when type is ashariya
    char c;               // used when type is harf
    std::string s;        // used when type is lafz
    bool b;               // used when type is sachai

    Value();
    Value(int v);
    Value(long long v);
    Value(double v);
    Value(char v);
    Value(const char* v);
    Value(const std::string& v);
    Value(bool v);
    Value(const Value& other) = default;

    // keeps an ashariya variable an ashariya when an adad is stored in it
    Value& operator=(const Value& other);

    // the starting value of a declared variable, e.g. make("adad") = 0
    static Value make(const std::string& type);
};

// arithmetic
Value operator+(const Value& a, const Value& b);
Value operator-(const Value& a, const Value& b);
Value operator*(const Value& a, const Value& b);
Value operator/(const Value& a, const Value& b);
Value operator%(const Value& a, const Value& b);
Value operator-(const Value& a);

// comparison (the result is a sachai Value)
Value operator<(const Value& a, const Value& b);
Value operator>(const Value& a, const Value& b);
Value operator<=(const Value& a, const Value& b);
Value operator>=(const Value& a, const Value& b);
Value operator==(const Value& a, const Value& b);
Value operator!=(const Value& a, const Value& b);

// logic: aur, ya, nahi
Value citu_and(const Value& a, const Value& b);
Value citu_or(const Value& a, const Value& b);
Value citu_not(const Value& a);

// is this value true? (used by IFFALSE)
bool citu_truth(const Value& v);

// likho, parho, khatam
void citu_print(const Value& v);
void citu_read(Value& v);
void citu_exit();

#endif
