
#include "citu_runtime.h"
#include <iostream>
#include <cstdlib>
using namespace std;

//Making values 

Value::Value()                    : type(""),         i(0), f(0), c(0), s(""), b(false) {}
Value::Value(int v)               : type("adad"),     i(v), f(0), c(0), s(""), b(false) {}
Value::Value(long long v)         : type("adad"),     i(v), f(0), c(0), s(""), b(false) {}
Value::Value(double v)            : type("ashariya"), i(0), f(v), c(0), s(""), b(false) {}
Value::Value(char v)              : type("harf"),     i(0), f(0), c(v), s(""), b(false) {}
Value::Value(const char* v)       : type("lafz"),     i(0), f(0), c(0), s(v), b(false) {}
Value::Value(const string& v)     : type("lafz"),     i(0), f(0), c(0), s(v), b(false) {}
Value::Value(bool v)              : type("sachai"),   i(0), f(0), c(0), s(""), b(v) {}

Value& Value::operator=(const Value& other) {
    if (type == "ashariya" && other.type == "adad") {
        f = (double)other.i;              // ashariya x = 3;  ->  x is 3.0
        return *this;
    }
    type = other.type;
    i = other.i;
    f = other.f;
    c = other.c;
    s = other.s;
    b = other.b;
    return *this;
}

Value Value::make(const string& type) {
    if (type == "ashariya") return Value(0.0);
    if (type == "harf")     return Value('\0');
    if (type == "lafz")     return Value("");
    if (type == "sachai")   return Value(false);
    return Value(0);                      // adad
}

// Helpers 

void runtimeError(string message) {
    cout.flush();
    cerr << "\nRuntime error: " << message << "\n";
    exit(1);
}

// the value as a number (for adad, ashariya and harf)
double number(const Value& v) {
    if (v.type == "ashariya") return v.f;
    if (v.type == "harf")     return v.c;
    if (v.type == "sachai")   return v.b;
    return (double)v.i;
}

bool isFloat(const Value& a, const Value& b) {
    return a.type == "ashariya" || b.type == "ashariya";
}

// Arithmetic

Value operator+(const Value& a, const Value& b) {
    if (a.type == "lafz" && b.type == "lafz")
        return Value(a.s + b.s);          // joining two strings
    if (isFloat(a, b))
        return Value(number(a) + number(b));
    return Value(a.i + b.i);
}

Value operator-(const Value& a, const Value& b) {
    if (isFloat(a, b))
        return Value(number(a) - number(b));
    return Value(a.i - b.i);
}

Value operator*(const Value& a, const Value& b) {
    if (isFloat(a, b))
        return Value(number(a) * number(b));
    return Value(a.i * b.i);
}

Value operator/(const Value& a, const Value& b) {
    if (number(b) == 0)
        runtimeError("division by zero");
    if (isFloat(a, b))
        return Value(number(a) / number(b));
    return Value(a.i / b.i);              // adad / adad = whole number, like C++
}

Value operator%(const Value& a, const Value& b) {
    if (b.i == 0)
        runtimeError("division by zero");
    return Value(a.i % b.i);
}

Value operator-(const Value& a) {
    if (a.type == "ashariya")
        return Value(-a.f);
    return Value(-a.i);
}

// Comparison
// returns -1, 0 or 1, like comparing two words in a dictionary

int compare(const Value& a, const Value& b) {
    if (a.type == "lafz" && b.type == "lafz")
        return (a.s < b.s) ? -1 : (a.s > b.s) ? 1 : 0;
    double x = number(a), y = number(b);
    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

Value operator<(const Value& a, const Value& b)  { return Value(compare(a, b) < 0); }
Value operator>(const Value& a, const Value& b)  { return Value(compare(a, b) > 0); }
Value operator<=(const Value& a, const Value& b) { return Value(compare(a, b) <= 0); }
Value operator>=(const Value& a, const Value& b) { return Value(compare(a, b) >= 0); }
Value operator==(const Value& a, const Value& b) { return Value(compare(a, b) == 0); }
Value operator!=(const Value& a, const Value& b) { return Value(compare(a, b) != 0); }

// Logic 

bool citu_truth(const Value& v) {
    if (v.type == "sachai") return v.b;
    return number(v) != 0;
}

Value citu_and(const Value& a, const Value& b) { return Value(citu_truth(a) && citu_truth(b)); }
Value citu_or(const Value& a, const Value& b)  { return Value(citu_truth(a) || citu_truth(b)); }
Value citu_not(const Value& a)                 { return Value(!citu_truth(a)); }

// likho, parho, khatam 

void citu_print(const Value& v) {
    if (v.type == "ashariya")    cout << v.f;
    else if (v.type == "harf")   cout << v.c;
    else if (v.type == "lafz")   cout << v.s;
    else if (v.type == "sachai") cout << (v.b ? "sach" : "jhoot");
    else                         cout << v.i;
}

void citu_read(Value& v) {
    if (v.type == "ashariya")    cin >> v.f;
    else if (v.type == "harf")   cin >> v.c;
    else if (v.type == "lafz")   cin >> v.s;
    else if (v.type == "sachai") {
        string word;
        cin >> word;
        v.b = (word == "sach" || word == "1");
    }
    else {
        v.type = "adad";
        cin >> v.i;
    }

    if (cin.fail())
        runtimeError("the input does not match the variable's type");
}

void citu_exit() {
    cout.flush();
    exit(0);
}
