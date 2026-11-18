
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include <cctype>

using namespace std;

struct Token {
    string type;
    string lexeme;
    int line;
};

vector<Token> tokenList;
vector<string> errorList;

string src;
int pos = 0;
int line = 1;

// Check current character
char peek(int n = 0) {
    if (pos + n < src.size())
        return src[pos + n];

    return '\0';
}

// Move to next character
char advance() {
    char c = src[pos++];

    if (c == '\n')
        line++;

    return c;
}

// Add token
void addToken(string type, string lexeme, int ln) {
    tokenList.push_back({type, lexeme, ln});
}

// Add error
void addError(int ln, string msg) {
    errorList.push_back("line " + to_string(ln) + ": " + msg);
}

// Check letters
bool isLetter(char c) {
    return isalpha((unsigned char)c) || c == '_';
}

//Check digits
bool isDigit(char c) {
    return isdigit((unsigned char)c);
}

// Check keywords
string getKeyword(string word) {

    if (word == "shuru") return "SHURU";
    if (word == "khatam") return "KHATAM";
    if (word == "kholo") return "KHOLO";
    if (word == "agar") return "AGAR";
    if (word == "warna") return "WARNA";
    if (word == "chuno") return "CHUNO";
    if (word == "soorat") return "SOORAT";
    if (word == "baqi") return "BAQI";
    if (word == "har") return "HAR";
    if (word == "karo") return "KARO";
    if (word == "ruko") return "RUKO";
    if (word == "aagay") return "AAGAY";
    if (word == "wapis") return "WAPIS";
    if (word == "adad") return "ADAD";
    if (word == "ashariya") return "ASHARIYA";
    if (word == "harf") return "HARF";
    if (word == "lafz") return "LAFZ";
    if (word == "sachai") return "SACHAI";
    if (word == "khali") return "KHALI";
    if (word == "pakka") return "PAKKA";
    if (word == "sach") return "SACH";
    if (word == "jhoot") return "JHOOT";
    if (word == "kaam") return "KAAM";
    if (word == "jamaat") return "JAMAAT";
    if (word == "likho") return "LIKHO";
    if (word == "parho") return "PARHO";
    if (word == "aur") return "AUR";
    if (word == "ya") return "YA";
    if (word == "nahi") return "NAHI";

    return "";
}

// Read a word
string readWord() {
    string word = "";

    while (isLetter(peek()) || isDigit(peek())) {
        word += advance();
    }

    return word;
}

// Skip spaces and comments
void skipSpacesAndComments() {

    while (pos < src.size()) {

        char c = peek();

        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        }

        // Single line comment
        else if (c == '/' && peek(1) == '/') {

            while (pos < src.size() && peek() != '\n') {
                advance();
            }
        }

        // Multi-line comment
        else if (c == '/' && peek(1) == '*') {

            int startLine = line;

            advance();
            advance();

            while (pos < src.size() &&
                   !(peek() == '*' && peek(1) == '/')) {
                advance();
            }

            if (pos >= src.size()) {
                addError(startLine, "unclosed comment");
                return;
            }

            advance();
            advance();
        }

        else {
            break;
        }
    }
}

// Check identifiers and keywords
void lexWord() {

    int startLine = line;
    string word = readWord();

    // Check two word keywords
    if (word == "bnd" || word == "jab") {

        string partner;

        if (word == "bnd")
            partner = "kro";
        else
            partner = "tak";

        int savePos = pos;
        int saveLine = line;

        while (peek() == ' ' || peek() == '\t') {
            advance();
        }

        string nextWord = readWord();

        if (nextWord == partner) {

            if (word == "bnd")
                addToken("BND_KRO", "bnd kro", startLine);
            else
                addToken("JAB_TAK", "jab tak", startLine);
        }

        else {

            addError(startLine, "'" + word +
                     "' must be followed by '" + partner + "'");

            pos = savePos;
            line = saveLine;
        }

        return;
    }

    if (word == "kro" || word == "tak") {
        addError(startLine, "'" + word +
                 "' used without 'bnd' / 'jab'");
        return;
    }

    string type = getKeyword(word);

    if (type != "") {
        addToken(type, word, startLine);
    }

    else if (word.size() > 31) {
        addError(startLine, "identifier too long: " + word);
    }

    else {
        addToken("ID", word, startLine);
    }
}

// Check numbers
void lexNumber() {

    int startLine = line;
    string num = "";

    while (isDigit(peek())) {
        num += advance();
    }

    if (peek() == '.') {

        num += advance();

        if (!isDigit(peek())) {
            addError(startLine, "bad number '" + num +
                     "' (digit expected after '.')");
            return;
        }

        while (isDigit(peek())) {
            num += advance();
        }

        addToken("FLOAT_LIT", num, startLine);
    }

    else {
        addToken("INT_LIT", num, startLine);
    }
}

// Read one character and check escape sequences
bool readChar(string& text) {

    char c = advance();
    text += c;

    if (c == '\\') {

        char e = peek();

        if (e == 'n' || e == 't' || e == '\\' ||
            e == '\'' || e == '"' || e == '0') {

            text += advance();
        }

        else {
            return false;
        }
    }

    return true;
}

// Check character literals
void lexChar() {

    int startLine = line;
    string text = "'";

    advance();

    if (peek() == '\'') {
        advance();
        addError(startLine, "empty character literal");
        return;
    }

    if (peek() == '\n' || peek() == '\0') {
        addError(startLine, "unclosed character literal");
        return;
    }

    if (!readChar(text)) {
        addError(startLine, "unknown escape sequence");
    }

    if (peek() != '\'') {

        addError(startLine, "unclosed character literal");

        while (pos < src.size() &&
               peek() != '\'' && peek() != '\n') {
            advance();
        }

        if (peek() == '\'')
            advance();

        return;
    }

    text += advance();

    addToken("CHAR_LIT", text, startLine);
}

// Check string literals
void lexString() {

    int startLine = line;
    string text = "\"";

    advance();

    while (peek() != '"') {

        if (peek() == '\n' || peek() == '\0') {
            addError(startLine, "unclosed string literal");
            return;
        }

        if (!readChar(text)) {
            addError(startLine, "unknown escape sequence");
        }
    }

    text += advance();

    addToken("STRING_LIT", text, startLine);
}

// Check operators and symbols
bool lexSymbol() {

    int ln = line;
    char c = peek();
    char next = peek(1);

    string two = "";
    two += c;
    two += next;

    // Two-character operators
    if (two == "++") {
        addToken("INC", two, ln);
    }
    else if (two == "--") {
        addToken("DEC", two, ln);
    }
    else if (two == "==") {
        addToken("EQ", two, ln);
    }
    else if (two == "!=") {
        addToken("NEQ", two, ln);
    }
    else if (two == "<=") {
        addToken("LE", two, ln);
    }
    else if (two == ">=") {
        addToken("GE", two, ln);
    }
    else {

        // One-character operators and symbols
        string type = "";

        if (c == '+') type = "PLUS";
        else if (c == '-') type = "MINUS";
        else if (c == '*') type = "MUL";
        else if (c == '/') type = "DIV";
        else if (c == '%') type = "MOD";
        else if (c == '=') type = "ASSIGN";
        else if (c == '<') type = "LT";
        else if (c == '>') type = "GT";
        else if (c == '.') type = "DOT";
        else if (c == ';') type = "SEMICOLON";
        else if (c == ',') type = "COMMA";
        else if (c == '(') type = "LPAREN";
        else if (c == ')') type = "RPAREN";
        else if (c == ':') type = "COLON";

        if (type == "")
            return false;

        advance();

        addToken(type, string(1, c), ln);
        return true;
    }

    advance();
    advance();

    return true;
}

// Main func
void tokenize() {

    while (pos < src.size()) {

        skipSpacesAndComments();

        if (pos >= src.size())
            break;

        char c = peek();

        if (isLetter(c)) {
            lexWord();
        }

        else if (isDigit(c)) {
            lexNumber();
        }

        else if (c == '\'') {
            lexChar();
        }

        else if (c == '"') {
            lexString();
        }

        else if (!lexSymbol()) {

            addError(line, string("invalid character '") + c + "'");
            advance();
        }
    }

    addToken("EOF", "", line);
}


int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Usage: ./lexer program.citu\n";
        return 1;
    }

    string fileName = argv[1];

    ifstream file(fileName);

    if (!file) {
        cout << "Cannot open " << fileName << "\n";
        return 1;
    }

    stringstream buffer;
    buffer << file.rdbuf();

    src = buffer.str();

    tokenize();

    size_t dot = fileName.rfind('.');

    string base = fileName.substr(0, dot);

    ofstream tok(base + ".tok");

    for (const Token& t : tokenList) {

        tok << left << setw(4) << t.line
            << setw(13) << t.type
            << t.lexeme << "\n";
    }

    ofstream err(base + ".err");

    for (const string& e : errorList) {
        err << e << "\n";
    }

    cout << tokenList.size()
         << " tokens written to " << base << ".tok\n";

    if (errorList.empty()) {
        cout << "No lexical errors.\n";
    }

    else {

        cout << errorList.size()
             << " error(s) written to " << base << ".err:\n";

        for (const string& e : errorList) {
            cout << "  " << e << "\n";
        }
    }

    return errorList.empty() ? 0 : 1;
}
