#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cstdlib>
using namespace std;

struct Instr {
    string kind;
    string dest;
    string a;
    string op;
    string b;
    string text;
};

vector<Instr> code;
set<string> declared;
map<string, int> applied;

vector<string> tokenize(string line) {
    vector<string> words;
    size_t i = 0;
    while (i < line.size()) {
        if (line[i] == ' ') {
            i++;
            continue;
        }
        string word;
        if (line[i] == '"' || line[i] == '\'') {
            char quote = line[i];
            word += line[i++];
            while (i < line.size() && line[i] != quote) {
                if (line[i] == '\\' && i + 1 < line.size())
                    word += line[i++];
                word += line[i++];
            }
            if (i < line.size())
                word += line[i++];
        } else {
            while (i < line.size() && line[i] != ' ')
                word += line[i++];
        }
        words.push_back(word);
    }
    return words;
}

string removeComma(string s) {
    if (!s.empty() && s.back() == ',')
        s.pop_back();
    return s;
}

Instr parse(string line) {
    Instr in;
    in.kind = "other";
    in.text = line;
    vector<string> w = tokenize(line);
    if (w.empty())
        return in;

    if (w.size() >= 3 && w[1] == "=") {
        in.dest = w[0];
        if (w[2] == "CALL") {
            in.kind = "call";
            in.a = removeComma(w[3]);
            in.b = w[4];
        } else if (w.size() == 3) {
            in.kind = "copy";
            in.a = w[2];
        } else if (w.size() == 4) {
            in.kind = "unary";
            in.op = w[2];
            in.a = w[3];
        } else {
            in.kind = "binary";
            in.a = w[2];
            in.op = w[3];
            in.b = w[4];
        }
    }
    else if (w[0] == "LABEL")   { in.kind = "label";   in.a = w[1]; }
    else if (w[0] == "GOTO")    { in.kind = "goto";    in.a = w[1]; }
    else if (w[0] == "IFFALSE") { in.kind = "iffalse"; in.a = w[1]; in.b = w[3]; }
    else if (w[0] == "PRINT")   { in.kind = "print";   in.a = w[1]; }
    else if (w[0] == "READ")    { in.kind = "read";    in.a = w[1]; }
    else if (w[0] == "PARAM")   { in.kind = "param";   in.a = w[1]; }
    else if (w[0] == "RETURN")  { in.kind = "return";  in.a = (w.size() > 1) ? w[1] : ""; }
    else if (w[0] == "CALL")    { in.kind = "call";    in.a = removeComma(w[1]); in.b = w[2]; }

    return in;
}

string toText(const Instr& in) {
    string k = in.kind;
    if (k == "label")   return "LABEL " + in.a;
    if (k == "goto")    return "GOTO " + in.a;
    if (k == "iffalse") return "IFFALSE " + in.a + " GOTO " + in.b;
    if (k == "print")   return "PRINT " + in.a;
    if (k == "read")    return "READ " + in.a;
    if (k == "param")   return "PARAM " + in.a;
    if (k == "return")  return (in.a == "") ? "RETURN" : "RETURN " + in.a;
    if (k == "call")    return (in.dest == "" ? "" : in.dest + " = ") + "CALL " + in.a + ", " + in.b;
    if (k == "copy")    return in.dest + " = " + in.a;
    if (k == "unary")   return in.dest + " = " + in.op + " " + in.a;
    if (k == "binary")  return in.dest + " = " + in.a + " " + in.op + " " + in.b;
    return in.text;
}

void collectDeclared() {
    for (const Instr& in : code) {
        vector<string> w = tokenize(in.text);
        if (in.kind == "other" && w.size() >= 2 && w[0] == "DECL")
            declared.insert(w[1]);

        if (in.kind == "other" && w.size() >= 2 && w[0] == "FUNC") {
            size_t open = in.text.find('('), close = in.text.find(')');
            stringstream params(in.text.substr(open + 1, close - open - 1));
            string p;
            while (getline(params, p, ',')) {
                p.erase(0, p.find_first_not_of(' '));
                if (p != "")
                    declared.insert(p);
            }
        }
    }
}

bool isTemp(string s) {
    if (s.size() < 2 || s[0] != 't' || declared.count(s))
        return false;
    for (size_t i = 1; i < s.size(); i++)
        if (!isdigit((unsigned char)s[i]))
            return false;
    return true;
}

bool isInt(string s) {
    size_t i = (s.size() > 1 && s[0] == '-') ? 1 : 0;
    if (i >= s.size())
        return false;
    for (; i < s.size(); i++)
        if (!isdigit((unsigned char)s[i]))
            return false;
    return true;
}

bool isFloat(string s) {
    size_t dot = s.find('.');
    if (dot == string::npos || dot == 0 || dot == s.size() - 1)
        return false;
    return isInt(s.substr(0, dot)) && isInt(s.substr(dot + 1)) && s[dot + 1] != '-';
}

bool isNumber(string s) { return isInt(s) || isFloat(s); }
bool isBool(string s)   { return s == "sach" || s == "jhoot"; }

bool isLiteral(string s) {
    return isNumber(s) || isBool(s) || (!s.empty() && (s[0] == '"' || s[0] == '\''));
}

string boolText(bool v) { return v ? "sach" : "jhoot"; }

string floatText(double v) {
    ostringstream s;
    s << setprecision(15) << v;
    string r = s.str();
    if (r.find('e') != string::npos || r.find("inf") != string::npos || r.find("nan") != string::npos)
        return "";
    if (r.find('.') == string::npos)
        r += ".0";
    return r;
}

vector<string*> operands(Instr& in) {
    vector<string*> list;
    string k = in.kind;
    if (k == "copy" || k == "unary" || k == "iffalse" || k == "print" ||
        k == "param" || k == "read" || (k == "return" && in.a != ""))
        list.push_back(&in.a);
    if (k == "binary") {
        list.push_back(&in.a);
        list.push_back(&in.b);
    }
    return list;
}

int countUses(string name) {
    int count = 0;
    for (Instr& in : code)
        for (string* p : operands(in))
            if (*p == name)
                count++;
    return count;
}

int countJumpsTo(string label) {
    int count = 0;
    for (Instr& in : code) {
        if (in.kind == "goto" && in.a == label) count++;
        if (in.kind == "iffalse" && in.b == label) count++;
    }
    return count;
}

int findLabel(string label) {
    for (int i = 0; i < (int)code.size(); i++)
        if (code[i].kind == "label" && code[i].a == label)
            return i;
    return -1;
}

void removeDeleted() {
    vector<Instr> kept;
    for (Instr& in : code)
        if (in.kind != "deleted")
            kept.push_back(in);
    code = kept;
}

bool isRelational(string op) {
    return op == "<" || op == ">" || op == "<=" || op == ">=" || op == "==" || op == "!=";
}

string inverse(string op) {
    if (op == "<")  return ">=";
    if (op == ">=") return "<";
    if (op == ">")  return "<=";
    if (op == "<=") return ">";
    if (op == "==") return "!=";
    return "==";
}

string foldBinary(string a, string op, string b) {
    if (isInt(a) && isInt(b)) {
        long long x = stoll(a), y = stoll(b);
        if (op == "+") return to_string(x + y);
        if (op == "-") return to_string(x - y);
        if (op == "*") return to_string(x * y);
        if (op == "/" && y != 0) return to_string(x / y);
        if (op == "%" && y != 0) return to_string(x % y);
    }
    if (isNumber(a) && isNumber(b)) {
        double x = stod(a), y = stod(b);
        bool isFloatResult = isFloat(a) || isFloat(b);
        if (isFloatResult) {
            if (op == "+") return floatText(x + y);
            if (op == "-") return floatText(x - y);
            if (op == "*") return floatText(x * y);
            if (op == "/" && y != 0) return floatText(x / y);
        }
        if (op == "<")  return boolText(x < y);
        if (op == ">")  return boolText(x > y);
        if (op == "<=") return boolText(x <= y);
        if (op == ">=") return boolText(x >= y);
        if (op == "==") return boolText(x == y);
        if (op == "!=") return boolText(x != y);
    }
    if (isBool(a) && isBool(b)) {
        bool x = (a == "sach"), y = (b == "sach");
        if (op == "aur") return boolText(x && y);
        if (op == "ya")  return boolText(x || y);
        if (op == "==")  return boolText(x == y);
        if (op == "!=")  return boolText(x != y);
    }
    return "";
}

string simplify(string a, string op, string b) {
    bool bIsZero = (b == "0" || b == "0.0"), aIsZero = (a == "0" || a == "0.0");
    bool bIsOne = (b == "1" || b == "1.0"), aIsOne = (a == "1" || a == "1.0");
    if (op == "+" && bIsZero) return a;
    if (op == "+" && aIsZero) return b;
    if (op == "-" && bIsZero) return a;
    if (op == "*" && bIsOne)  return a;
    if (op == "*" && aIsOne)  return b;
    if (op == "/" && bIsOne)  return a;
    return "";
}

bool constantFolding() {
    bool changed = false;
    for (Instr& in : code) {
        if (in.kind == "binary") {
            string value = foldBinary(in.a, in.op, in.b);
            if (value != "") {
                applied["Constant folding"]++;
            } else {
                value = simplify(in.a, in.op, in.b);
                if (value != "")
                    applied["Algebraic simplification"]++;
            }
            if (value != "") {
                in.kind = "copy";
                in.a = value;
                in.op = in.b = "";
                changed = true;
            }
        }
        else if (in.kind == "unary") {
            string value = "";
            if (in.op == "-" && isNumber(in.a))
                value = (in.a[0] == '-') ? in.a.substr(1) : "-" + in.a;
            if (in.op == "nahi" && isBool(in.a))
                value = boolText(in.a == "jhoot");
            if (value != "") {
                in.kind = "copy";
                in.a = value;
                in.op = "";
                applied["Constant folding"]++;
                changed = true;
            }
        }
        else if (in.kind == "copy" && in.dest == in.a) {
            in.kind = "deleted";
            applied["Useless copy removed"]++;
            changed = true;
        }
    }
    removeDeleted();
    return changed;
}

bool constantPropagation() {
    bool changed = false;
    for (Instr& in : code) {
        if (in.kind == "copy" && isTemp(in.dest) && isLiteral(in.a)) {
            string temp = in.dest, value = in.a;
            in.kind = "deleted";
            for (Instr& other : code)
                for (string* p : operands(other))
                    if (*p == temp)
                        *p = value;
            applied["Constant propagation"]++;
            changed = true;
        }
    }
    removeDeleted();
    return changed;
}

bool removeExtraCopies() {
    bool changed = false;
    for (int i = 0; i + 1 < (int)code.size(); i++) {
        Instr& first = code[i];
        Instr& second = code[i + 1];
        bool makesValue = first.kind == "binary" || first.kind == "unary" ||
                          first.kind == "copy" || (first.kind == "call" && first.dest != "");

        if (makesValue && isTemp(first.dest) && second.kind == "copy" &&
            second.a == first.dest && countUses(first.dest) == 1) {
            first.dest = second.dest;
            second.kind = "deleted";
            applied["Extra copy removed"]++;
            changed = true;
            i++;
        }
    }
    removeDeleted();
    return changed;
}

bool deadCodeElimination() {
    bool changed = false;
    for (Instr& in : code) {
        bool makesValue = in.kind == "binary" || in.kind == "unary" || in.kind == "copy" || in.kind == "call";
        if (makesValue && isTemp(in.dest) && countUses(in.dest) == 0) {
            if (in.kind == "call")
                in.dest = "";
            else
                in.kind = "deleted";
            applied["Dead code removed"]++;
            changed = true;
        }
    }
    removeDeleted();
    return changed;
}

bool constantConditions() {
    bool changed = false;
    for (Instr& in : code) {
        if (in.kind == "iffalse" && in.a == "sach") {
            in.kind = "deleted";
            applied["Constant condition"]++;
            changed = true;
        }
        else if (in.kind == "iffalse" && in.a == "jhoot") {
            in.kind = "goto";
            in.a = in.b;
            in.b = "";
            applied["Constant condition"]++;
            changed = true;
        }
    }
    removeDeleted();
    return changed;
}

bool invertConditions() {
    bool changed = false;
    for (int i = 0; i + 3 < (int)code.size(); i++) {
        Instr& test = code[i];
        Instr& jumpIf = code[i + 1];
        Instr& jump = code[i + 2];

        if (test.kind != "binary" || !isRelational(test.op) || !isTemp(test.dest))
            continue;
        if (jumpIf.kind != "iffalse" || jumpIf.a != test.dest || jump.kind != "goto")
            continue;
        if (countUses(test.dest) != 1)
            continue;

        bool targetIsNext = false;
        for (int j = i + 3; j < (int)code.size() && code[j].kind == "label"; j++)
            if (code[j].a == jumpIf.b)
                targetIsNext = true;
        if (!targetIsNext)
            continue;

        test.op = inverse(test.op);
        jumpIf.b = jump.a;
        jump.kind = "deleted";
        applied["Condition inverted"]++;
        changed = true;
    }
    removeDeleted();
    return changed;
}

bool isBoundary(const Instr& in) {
    if (in.kind == "label")
        return true;
    if (in.kind == "other") {
        string first = tokenize(in.text)[0];
        return first == "FUNC" || first == "ENDFUNC" || first == "CLASS" || first == "ENDCLASS";
    }
    return false;
}

bool removeUnreachable() {
    bool changed = false;
    for (int i = 0; i < (int)code.size(); i++) {
        bool stops = code[i].kind == "goto" || code[i].kind == "return" ||
                     (code[i].kind == "other" && code[i].text == "EXIT");
        if (!stops)
            continue;
        int j = i + 1;
        while (j < (int)code.size() && !isBoundary(code[j])) {
            code[j].kind = "deleted";
            applied["Unreachable code removed"]++;
            changed = true;
            j++;
        }
        i = j - 1;
    }
    removeDeleted();
    return changed;
}

bool removeJumpsToNext() {
    bool changed = false;
    for (int i = 0; i < (int)code.size(); i++) {
        Instr& in = code[i];
        if (in.kind != "goto" && in.kind != "iffalse")
            continue;
        string target = (in.kind == "goto") ? in.a : in.b;
        for (int j = i + 1; j < (int)code.size() && code[j].kind == "label"; j++) {
            if (code[j].a == target) {
                in.kind = "deleted";
                applied["Jump to next line removed"]++;
                changed = true;
                break;
            }
        }
    }
    removeDeleted();
    return changed;
}

bool jumpThreading() {
    bool changed = false;
    for (Instr& in : code) {
        if (in.kind != "goto" && in.kind != "iffalse")
            continue;
        string& target = (in.kind == "goto") ? in.a : in.b;
        int j = findLabel(target);
        if (j < 0)
            continue;
        while (j < (int)code.size() && code[j].kind == "label")
            j++;
        if (j < (int)code.size() && code[j].kind == "goto" && code[j].a != target) {
            target = code[j].a;
            applied["Jump to jump shortened"]++;
            changed = true;
        }
    }
    return changed;
}

bool mergeLabels() {
    bool changed = false;
    for (int i = 0; i + 1 < (int)code.size(); i++) {
        if (code[i].kind == "label" && code[i + 1].kind == "label") {
            string keep = code[i].a, drop = code[i + 1].a;
            for (Instr& in : code) {
                if (in.kind == "goto" && in.a == drop) in.a = keep;
                if (in.kind == "iffalse" && in.b == drop) in.b = keep;
            }
            code[i + 1].kind = "deleted";
            applied["Labels merged"]++;
            changed = true;
            removeDeleted();
            i--;
        }
    }
    return changed;
}

bool removeUnusedLabels() {
    bool changed = false;
    for (Instr& in : code) {
        if (in.kind == "label" && countJumpsTo(in.a) == 0) {
            in.kind = "deleted";
            applied["Unused label removed"]++;
            changed = true;
        }
    }
    removeDeleted();
    return changed;
}

void optimize() {
    for (int round = 1; round <= 50; round++) {
        bool changed = false;
        changed |= constantFolding();
        changed |= constantPropagation();
        changed |= removeExtraCopies();
        changed |= deadCodeElimination();
        changed |= constantConditions();
        changed |= invertConditions();
        changed |= removeUnreachable();
        changed |= removeJumpsToNext();
        changed |= jumpThreading();
        changed |= mergeLabels();
        changed |= removeUnusedLabels();
        if (!changed)
            break;
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: optimizer program.citu\n";
        return 1;
    }

    string fileName = argv[1];
    string baseName = fileName.substr(0, fileName.rfind('.'));

    ifstream in(baseName + ".tac");
    if (!in) {
        cout << "Cannot open " << baseName << ".tac (run codegen first)\n";
        return 1;
    }

    string line;
    while (getline(in, line))
        if (line != "")
            code.push_back(parse(line));

    int before = code.size();
    collectDeclared();
    optimize();

    ofstream out(baseName + "_opt.tac");
    for (const Instr& instr : code)
        out << toText(instr) << "\n";

    cout << "Instructions: " << before << " -> " << code.size()
         << " (" << before - code.size() << " removed)\n";
    for (auto& a : applied)
        cout << "  " << left << setw(28) << a.first << a.second << "\n";
    cout << "Optimised code written to " << baseName << "_opt.tac\n";
    return 0;
}
