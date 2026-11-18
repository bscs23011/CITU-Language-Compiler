#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstdlib>

using namespace std;

struct Token {
    string type;
    string lexeme;
    int line;
};

struct Node {
    string type;
    string value;
    int line;
    vector<Node*> children;
};

vector<Token> tokens;
int pos = 0;
string baseName;

// Create AST node
Node* makeNode(string type, string value, int line) {
    Node* n = new Node;
    n->type = type;
    n->value = value;
    n->line = line;
    return n;
}

// Get current token type
string peek(int n = 0) {
    if (pos + n < tokens.size())
        return tokens[pos + n].type;
    return "EOF";
}

// Get current token
Token current() {
    return tokens[pos];
}

// Move to next token
Token advance() {
    Token t = tokens[pos];
    if (pos < tokens.size() - 1)
        pos++;
    return t;
}

// Display syntax error and stop parser
void syntaxError(string msg, int line = -1) {
    if (line == -1)
        line = current().line;
    string error = "[PARSER] line " + to_string(line) + ": " + msg;
    ofstream file(baseName + ".err");
    file << error << "\n";
    cout << "Syntax error!\n" << error << "\n";
    exit(1);
}

// Get current token text for error messages
string found() {
    if (peek() == "EOF")
        return "end of file";
    return "'" + current().lexeme + "'";
}

// Check and consume expected token
Token expect(string type, string text) {
    if (peek() != type) {
        if (type == "SEMICOLON" && pos > 0) {
            syntaxError("missing ';' after '" +
                        tokens[pos - 1].lexeme + "'",
                        tokens[pos - 1].line);
        }
        syntaxError("expected '" + text +
                    "' but found " + found());
    }
    return advance();
}

// Check basic data types
bool isBasicType(string t) {
    return t == "ADAD" ||
           t == "ASHARIYA" ||
           t == "HARF" ||
           t == "LAFZ" ||
           t == "SACHAI";
}

// Check whether a declaration starts here
bool isDeclarationStart() {
    if (isBasicType(peek()))
        return true;
    if (peek() == "ID" && peek(1) == "ID")
        return true;
    return false;
}

// Read a data type
string parseType() {
    if (isBasicType(peek()) || peek() == "ID")
        return advance().lexeme;
    syntaxError("expected a type but found " + found());
    return "";
}

// Forward declarations
Node* parseStatement();
Node* parseExpression();
Node* parseBlock();


// Create binary operation node
Node* makeBinary(Token op, Node* left, Node* right) {
    Node* n = makeNode("BinaryOp", op.lexeme, op.line);
    n->children.push_back(left);
    n->children.push_back(right);
    return n;
}


// Read basic values
Node* parsePrimary() {
    Token t = current();
    if (peek() == "INT_LIT") {
        advance();
        return makeNode("IntLit", t.lexeme, t.line);
    }
    if (peek() == "FLOAT_LIT") {
        advance();
        return makeNode("FloatLit", t.lexeme, t.line);
    }
    if (peek() == "CHAR_LIT") {
        advance();
        return makeNode("CharLit", t.lexeme, t.line);
    }
    if (peek() == "STRING_LIT") {
        advance();
        return makeNode("StringLit", t.lexeme, t.line);
    }
    if (peek() == "SACH" || peek() == "JHOOT") {
        advance();
        return makeNode("BoolLit", t.lexeme, t.line);
    }
    if (peek() == "ID") {
        advance();
        return makeNode("Id", t.lexeme, t.line);
    }
    if (peek() == "LPAREN") {
        advance();
        Node* n = parseExpression();
        expect("RPAREN", ")");
        return n;
    }
    syntaxError("expected an expression but found " + found());
    return nullptr;
}


// Function calls, member access and postfix operators
Node* parsePostfix() {
    Node* n = parsePrimary();
    while (true) {
        if (peek() == "LPAREN") {
            Token open = advance();
            Node* call;
            if (n->type == "Id") {
                call = makeNode("Call", n->value, open.line);
            }
            else if (n->type == "Member") {
                call = makeNode("MethodCall", n->value, open.line);
                call->children.push_back(n->children[0]);
            }
            else {
                syntaxError("only a function name can be called");
                return nullptr;
            }
            if (peek() != "RPAREN") {
                call->children.push_back(parseExpression());
                while (peek() == "COMMA") {
                    advance();
                    call->children.push_back(parseExpression());
                }
            }
            expect("RPAREN", ")");
            n = call;
        }
        else if (peek() == "DOT") {
            advance();
            Token name = expect("ID", "member name");
            Node* member = makeNode("Member", name.lexeme, name.line);
            member->children.push_back(n);
            n = member;
        }
        else if (peek() == "INC" || peek() == "DEC") {
            Token op = advance();
            Node* post = makeNode("PostfixOp", op.lexeme, op.line);
            post->children.push_back(n);
            n = post;
        }
        else {
            break;
        }
    }
    return n;
}


// Unary operators
Node* parseUnary() {
    if (peek() == "NAHI" ||
        peek() == "MINUS" ||
        peek() == "INC" ||
        peek() == "DEC") {
        Token op = advance();
        Node* n = makeNode("UnaryOp", op.lexeme, op.line);
        n->children.push_back(parseUnary());
        return n;
    }
    return parsePostfix();
}


// Multiplication, division and modulus
Node* parseTerm() {
    Node* left = parseUnary();
    while (peek() == "MUL" ||
           peek() == "DIV" ||
           peek() == "MOD") {
        Token op = advance();
        left = makeBinary(op, left, parseUnary());
    }
    return left;
}

// Addition and subtraction
Node* parseAdditive() {
    Node* left = parseTerm();
    while (peek() == "PLUS" || peek() == "MINUS") {
        Token op = advance();
        left = makeBinary(op, left, parseTerm());
    }
    return left;
}

// Relational operators
Node* parseRelational() {
    Node* left = parseAdditive();
    while (peek() == "LT" ||
           peek() == "GT" ||
           peek() == "LE" ||
           peek() == "GE") {
        Token op = advance();
        left = makeBinary(op, left, parseAdditive());
    }
    return left;
}

// Equality operators
Node* parseEquality() {
    Node* left = parseRelational();
    while (peek() == "EQ" || peek() == "NEQ") {
        Token op = advance();
        left = makeBinary(op, left, parseRelational());
    }
    return left;
}

// Logical AND
Node* parseAnd() {
    Node* left = parseEquality();
    while (peek() == "AUR") {
        Token op = advance();
        left = makeBinary(op, left, parseEquality());
    }
    return left;
}

// Logical OR
Node* parseOr() {
    Node* left = parseAnd();
    while (peek() == "YA") {
        Token op = advance();
        left = makeBinary(op, left, parseAnd());
    }
    return left;
}

// Assignment
Node* parseExpression() {
    Node* left = parseOr();
    if (peek() == "ASSIGN") {
        if (left->type != "Id" && left->type != "Member")
            syntaxError("left side of '=' must be a variable");
        Token op = advance();
        Node* n = makeNode("Assign", "=", op.line);
        n->children.push_back(left);
        n->children.push_back(parseExpression());
        return n;
    }
    return left;
}


// Variable declaration
Node* parseVarDecl() {
    int line = current().line;
    string type = parseType();
    Token name = expect("ID", "variable name");
    Node* n = makeNode("VarDecl", type + " " + name.lexeme, line);
    if (peek() == "ASSIGN") {
        advance();
        n->children.push_back(parseExpression());
    }
    expect("SEMICOLON", ";");
    return n;
}

// Constant declaration
Node* parseConstDecl() {
    int line = expect("PAKKA", "pakka").line;
    string type = parseType();
    Token name = expect("ID", "constant name");
    expect("ASSIGN", "=");
    Node* n = makeNode("ConstDecl", type + " " + name.lexeme, line);
    n->children.push_back(parseExpression());
    expect("SEMICOLON", ";");
    return n;
}

// Function definition
Node* parseFunction() {
    int line = expect("KAAM", "kaam").line;
    string returnType;
    if (peek() == "KHALI")
        returnType = advance().lexeme;
    else
        returnType = parseType();
    Token name = expect("ID", "function name");
    Node* func = makeNode("Function",
                          returnType + " " + name.lexeme, line);
    expect("LPAREN", "(");
    Node* params = makeNode("Params", "", line);
    if (peek() != "RPAREN") {
        while (true) {
            int pLine = current().line;
            string pType = parseType();
            Token pName = expect("ID", "parameter name");
            params->children.push_back(
                makeNode("Param", pType + " " + pName.lexeme, pLine)
            );
            if (peek() != "COMMA")
                break;
            advance();
        }
    }
    expect("RPAREN", ")");
    func->children.push_back(params);
    func->children.push_back(parseBlock());
    return func;
}

// Class definition
Node* parseClass() {
    int line = expect("JAMAAT", "jamaat").line;
    Token name = expect("ID", "class name");
    Node* cls = makeNode("Class", name.lexeme, line);
    expect("KHOLO", "kholo");
    while (peek() != "BND_KRO") {
        if (peek() == "KAAM")
            cls->children.push_back(parseFunction());
        else if (isBasicType(peek()) || peek() == "ID")
            cls->children.push_back(parseVarDecl());
        else
            syntaxError("expected a variable or function inside class but found " + found());
    }
    expect("BND_KRO", "bnd kro");
    expect("SEMICOLON", ";");
    return cls;
}


// statement: Code block
Node* parseBlock() {
    int line = expect("KHOLO", "kholo").line;
    Node* block = makeNode("Block", "", line);
    while (peek() != "BND_KRO") {
        if (peek() == "EOF") {
            syntaxError("missing 'bnd kro' (block opened on line " +
                        to_string(line) + ")");
        }
        block->children.push_back(parseStatement());
    }
    expect("BND_KRO", "bnd kro");
    return block;
}
// If and else
Node* parseIf() {
    int line = expect("AGAR", "agar").line;
    Node* n = makeNode("If", "", line);
    expect("LPAREN", "(");
    n->children.push_back(parseExpression());
    expect("RPAREN", ")");
    n->children.push_back(parseBlock());
    if (peek() == "WARNA") {
        int elseLine = advance().line;
        Node* elsePart = makeNode("Else", "", elseLine);
        if (peek() == "AGAR")
            elsePart->children.push_back(parseIf());
        else
            elsePart->children.push_back(parseBlock());
        n->children.push_back(elsePart);
    }
    return n;
}

// While loop
Node* parseWhile() {
    int line = expect("JAB_TAK", "jab tak").line;
    Node* n = makeNode("While", "", line);
    expect("LPAREN", "(");
    n->children.push_back(parseExpression());
    expect("RPAREN", ")");
    n->children.push_back(parseBlock());
    return n;
}

// For loop
Node* parseFor() {
    int line = expect("HAR", "har").line;
    Node* n = makeNode("For", "", line);
    expect("LPAREN", "(");
    // Initialization
    if (peek() == "SEMICOLON") {
        n->children.push_back(makeNode("Empty", "", line));
    }
    else if (isDeclarationStart()) {
        int dLine = current().line;
        string type = parseType();
        Token name = expect("ID", "variable name");
        expect("ASSIGN", "=");
        Node* decl = makeNode("VarDecl", type + " " + name.lexeme, dLine);
        decl->children.push_back(parseExpression());
        n->children.push_back(decl);
    }
    else {
        n->children.push_back(parseExpression());
    }
    expect("SEMICOLON", ";");
    // Condition
    if (peek() == "SEMICOLON")
        n->children.push_back(makeNode("Empty", "", line));
    else
        n->children.push_back(parseExpression());
    expect("SEMICOLON", ";");
    // Update
    if (peek() == "RPAREN")
        n->children.push_back(makeNode("Empty", "", line));
    else
        n->children.push_back(parseExpression());
    expect("RPAREN", ")");
    n->children.push_back(parseBlock());
    return n;
}

// Do-while loop
Node* parseDoWhile() {
    int line = expect("KARO", "karo").line;
    Node* n = makeNode("DoWhile", "", line);
    n->children.push_back(parseBlock());
    expect("JAB_TAK", "jab tak");
    expect("LPAREN", "(");
    n->children.push_back(parseExpression());
    expect("RPAREN", ")");
    expect("SEMICOLON", ";");
    return n;
}

// Switch statement
Node* parseSwitch() {
    int line = expect("CHUNO", "chuno").line;
    Node* n = makeNode("Switch", "", line);
    expect("LPAREN", "(");
    n->children.push_back(parseExpression());
    expect("RPAREN", ")");
    expect("KHOLO", "kholo");
    // Read cases
    while (peek() == "SOORAT") {
        int cLine = advance().line;
        if (peek() != "INT_LIT" && peek() != "CHAR_LIT")
            syntaxError("expected a number or character after 'soorat' but found " + found());
        Node* c = makeNode("Case", advance().lexeme, cLine);
        expect("COLON", ":");
        while (peek() != "SOORAT" &&
               peek() != "BAQI" &&
               peek() != "BND_KRO") {
            if (peek() == "EOF")
                syntaxError("missing 'bnd kro' at end of chuno");
            c->children.push_back(parseStatement());
        }
        n->children.push_back(c);
    }

    // Default case
    if (peek() == "BAQI") {
        int dLine = advance().line;
        expect("COLON", ":");
        Node* d = makeNode("Default", "", dLine);
        while (peek() != "BND_KRO") {
            if (peek() == "EOF")
                syntaxError("missing 'bnd kro' at end of chuno");
            if (peek() == "SOORAT")
                syntaxError("'soorat' cannot come after 'baqi'");
            d->children.push_back(parseStatement());
        }
        n->children.push_back(d);
    }
    expect("BND_KRO", "bnd kro");
    return n;
}

// Print statement
Node* parsePrint() {
    int line = expect("LIKHO", "likho").line;
    Node* n = makeNode("Print", "", line);
    expect("LPAREN", "(");
    n->children.push_back(parseExpression());
    while (peek() == "COMMA") {
        advance();
        n->children.push_back(parseExpression());
    }
    expect("RPAREN", ")");
    expect("SEMICOLON", ";");
    return n;
}

// Input statement
Node* parseInput() {
    int line = expect("PARHO", "parho").line;
    Node* n = makeNode("Input", "", line);
    expect("LPAREN", "(");
    Token name = expect("ID", "variable name");
    Node* target = makeNode("Id", name.lexeme, name.line);
    while (peek() == "DOT") {
        advance();
        Token field = expect("ID", "member name");
        Node* member = makeNode("Member", field.lexeme, field.line);
        member->children.push_back(target);
        target = member;
    }
    n->children.push_back(target);
    expect("RPAREN", ")");
    expect("SEMICOLON", ";");
    return n;
}


// statement: Read any statement
Node* parseStatement() {
    string t = peek();
    if (isDeclarationStart())
        return parseVarDecl();
    if (t == "PAKKA")
        return parseConstDecl();
    if (t == "AGAR")
        return parseIf();
    if (t == "CHUNO")
        return parseSwitch();
    if (t == "JAB_TAK")
        return parseWhile();
    if (t == "HAR")
        return parseFor();
    if (t == "KARO")
        return parseDoWhile();
    if (t == "LIKHO")
        return parsePrint();
    if (t == "PARHO")
        return parseInput();
    if (t == "KHOLO")
        return parseBlock();
    // Return statement
    if (t == "WAPIS") {
        int line = advance().line;
        Node* n = makeNode("Return", "", line);
        if (peek() != "SEMICOLON")
            n->children.push_back(parseExpression());
        expect("SEMICOLON", ";");
        return n;
    }
    // Break statement
    if (t == "RUKO") {
        int line = advance().line;
        expect("SEMICOLON", ";");
        return makeNode("Break", "", line);
    }
    // Continue statement
    if (t == "AAGAY") {
        int line = advance().line;
        expect("SEMICOLON", ";");
        return makeNode("Continue", "", line);
    }
    // Exit statement
    if (t == "KHATAM") {
        int line = advance().line;
        expect("SEMICOLON", ";");
        return makeNode("Exit", "", line);
    }
    if (t == "WARNA")
        syntaxError("'warna' without 'agar'");
    if (t == "KAAM" || t == "JAMAAT")
        syntaxError("functions and classes must be outside 'shuru'");
    // Expression statement
    Node* n = parseExpression();
    expect("SEMICOLON", ";");
    return n;
}


// Read complete program
Node* parseProgram() {
    Node* program = makeNode("Program", "", 1);
    // Read declarations before main
    while (peek() != "SHURU") {
        if (peek() == "PAKKA")
            program->children.push_back(parseConstDecl());
        else if (peek() == "KAAM")
            program->children.push_back(parseFunction());
        else if (peek() == "JAMAAT")
            program->children.push_back(parseClass());
        else if (peek() == "EOF")
            syntaxError("missing 'shuru' (main program)");
        else
            syntaxError("expected 'shuru', 'kaam', 'jamaat' or 'pakka' but found " + found());
    }
    expect("SHURU", "shuru");
    Node* mainBlock = parseBlock();
    mainBlock->type = "MainBlock";
    program->children.push_back(mainBlock);
    if (peek() != "EOF")
        syntaxError("unexpected " + found() + " after the main program");
    return program;
}

// token file reading
void readTokens(string fileName) {
    ifstream file(fileName);
    if (!file) {
        cout << "Cannot open " << fileName << " (run the lexer first)\n";
        exit(1);
    }
    string row;
    while (getline(file, row)) {
        if (row.empty())
            continue;
        stringstream ss(row);
        Token t;
        ss >> t.line >> t.type;
        string rest;
        getline(ss, rest);
        size_t start = rest.find_first_not_of(' ');
        if (start == string::npos)
            t.lexeme = "";
        else
            t.lexeme = rest.substr(start);
        tokens.push_back(t);
    }
    if (tokens.empty() || tokens.back().type != "EOF") {
        int lastLine = 1;
        if (!tokens.empty())
            lastLine = tokens.back().line;
        tokens.push_back({"EOF", "", lastLine});
    }
}


// writing ast file
void writeTree(ofstream& file, Node* n, int depth) {
    file << string(depth * 2, ' ') << n->type;
    if (n->value != "")
        file << " " << n->value;
    file << "\n";
    for (Node* child : n->children) {
        writeTree(file, child, depth + 1);
    }
}



int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: parser program.citu\n";
        return 1;
    }
    string fileName = argv[1];
    size_t dot = fileName.rfind('.');
    baseName = fileName.substr(0, dot);
    // Check lexer errors first
    ifstream oldErr(baseName + ".err");
    string firstLine;
    if (oldErr && getline(oldErr, firstLine) &&
        firstLine.find("[LEXER]") == 0) {
        cout << "The lexer found errors in "
             << baseName << ".err. Fix them first.\n";
        return 1;
    }
    oldErr.close();

    // Read tokens
    readTokens(baseName + ".tok");

    // Parse program and create AST
    Node* tree = parseProgram();

    // Save AST
    ofstream ast(baseName + ".ast");
    writeTree(ast, tree, 0);
    
    // Create empty error file
    ofstream err(baseName + ".err");
    cout << "No syntax errors.\n";
    cout << "AST written to " << baseName << ".ast\n";
    return 0;
}
