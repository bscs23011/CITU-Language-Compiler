// Citu Semantic Analyzer
// Reads the AST made by the parser, builds the symbol table and checks
// that the program makes sense (declarations, scopes, types, ...).
//
// Usage:   semantic program.citu
// Input:   program.ast  (made by the parser)
// Output:  program.sym  (symbol table)
//          program.err  (semantic errors, if any)

#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cstdlib>
using namespace std;

// ---------------- Data structures ----------------

// One node of the AST (same as in the parser)
struct Node {
    string type;              // e.g. VarDecl, If, BinaryOp
    string value;             // e.g. "adad sum", "+", "marks"
    int line;
    vector<Node*> children;
};

// One entry of the symbol table (Section 3.2 of the document)
struct Symbol {
    string name;
    string kind;              // variable, constant, parameter, function, class, field, method
    string type;              // adad, ashariya, harf, lafz, sachai, khali or a class name
    int scope;                // 0 = global, 1 = inside the first block, ...
    int line;                 // line where it was declared
    vector<string> params;    // functions and methods only: the parameter types
};

// The members of one class
struct ClassInfo {
    map<string, Symbol> fields;
    map<string, Symbol> methods;
};

vector< map<string, Symbol> > scopes;   // stack of scopes, scopes[0] = global
vector<Symbol> allSymbols;              // every symbol declared, for the .sym file
map<string, ClassInfo> classes;         // class name -> its members
vector<string> errors;

string currentReturnType = "";          // return type of the function being checked ("" = not in a function)
int loopDepth = 0;                      // how many loops we are inside
int switchDepth = 0;                    // how many chuno we are inside

// ---------------- Helper functions ----------------

void semanticError(int line, string message) {
    errors.push_back("[SEMANTIC] line " + to_string(line) + ": " + message);
}

// "adad sum"  ->  type = "adad", name = "sum"
void splitTypeAndName(string value, string& type, string& name) {
    size_t space = value.find(' ');
    type = value.substr(0, space);
    name = value.substr(space + 1);
}

bool isBasicType(string t) {
    return t == "adad" || t == "ashariya" || t == "harf" ||
           t == "lafz" || t == "sachai";
}

bool isKnownType(string t) {
    return isBasicType(t) || classes.count(t) > 0;
}

bool isNumber(string t) {
    return t == "adad" || t == "ashariya";
}

// Can a value of type 'value' be stored in a variable of type 'target'?
bool canAssign(string target, string value) {
    if (target == "error" || value == "error")
        return true;                  // an error was already reported, don't report again
    if (target == value)
        return true;
    if (target == "ashariya" && value == "adad")
        return true;                  // a whole number can go into a float
    return false;
}

// ---------------- Symbol table ----------------

void openScope() {
    scopes.push_back(map<string, Symbol>());
}

void closeScope() {
    scopes.pop_back();
}

int currentScope() {
    return scopes.size() - 1;
}

// Add a name to the current scope.
// Rule: a name cannot be declared twice in the same scope.
void declare(string name, string kind, string type, int line, vector<string> params = {}) {
    if (scopes.back().count(name)) {
        int firstLine = scopes.back()[name].line;
        semanticError(line, "'" + name + "' is already declared in this scope (on line " + to_string(firstLine) + ")");
        return;
    }

    Symbol s;
    s.name = name;
    s.kind = kind;
    s.type = type;
    s.scope = currentScope();
    s.line = line;
    s.params = params;

    scopes.back()[name] = s;
    allSymbols.push_back(s);
}

// Find a name: search from the innermost scope out to the global scope.
// Returns nullptr if the name is not declared anywhere.
Symbol* lookup(string name) {
    for (int i = scopes.size() - 1; i >= 0; i--) {
        if (scopes[i].count(name))
            return &scopes[i][name];
    }
    return nullptr;
}

// The parameter types of a function, read from its Params node
vector<string> getParamTypes(Node* params) {
    vector<string> types;
    for (Node* p : params->children) {
        string type, name;
        splitTypeAndName(p->value, type, name);
        types.push_back(type);
    }
    return types;
}

// ---------------- Expressions ----------------
// typeOf() checks an expression and returns its type.
// It returns "error" when something is wrong, so the same mistake
// is not reported again by the expression around it.

string typeOf(Node* n);

// The target of =, ++, -- or parho must be something that can change
void checkCanChange(Node* target) {
    if (target->type == "Id") {
        Symbol* s = lookup(target->value);
        if (s != nullptr && s->kind == "constant")
            semanticError(target->line, "'" + target->value + "' is a constant (pakka) and cannot be changed");
    }
    else if (target->type != "Member") {
        semanticError(target->line, "only a variable can be changed");
    }
}

// Check the arguments of a call against the parameter types.
// firstArg = index of the first argument among the node's children.
void checkArguments(Node* call, int firstArg, string name, vector<string> params) {
    int given = call->children.size() - firstArg;

    if (given != (int)params.size()) {
        semanticError(call->line, "'" + name + "' needs " + to_string(params.size()) +
                      " argument(s) but " + to_string(given) + " given");
        for (int i = firstArg; i < (int)call->children.size(); i++)
            typeOf(call->children[i]);           // still check the arguments themselves
        return;
    }

    for (int i = 0; i < given; i++) {
        string argType = typeOf(call->children[firstArg + i]);
        if (!canAssign(params[i], argType))
            semanticError(call->line, "argument " + to_string(i + 1) + " of '" + name +
                          "' must be " + params[i] + ", found " + argType);
    }
}

// Type of a BinaryOp node, e.g.  a + b,  x < 10,  p aur q
string typeOfBinary(Node* n) {
    string op = n->value;
    string left = typeOf(n->children[0]);
    string right = typeOf(n->children[1]);

    if (left == "error" || right == "error")
        return "error";

    if (op == "+" && left == "lafz" && right == "lafz")
        return "lafz";                                       // joining two strings

    if (op == "+" || op == "-" || op == "*" || op == "/") {
        if (isNumber(left) && isNumber(right)) {
            if (left == "ashariya" || right == "ashariya")
                return "ashariya";                           // adad + ashariya = ashariya
            return "adad";
        }
    }
    else if (op == "%") {
        if (left == "adad" && right == "adad")
            return "adad";
    }
    else if (op == "<" || op == ">" || op == "<=" || op == ">=") {
        if ((isNumber(left) && isNumber(right)) || (left == "harf" && right == "harf"))
            return "sachai";
    }
    else if (op == "==" || op == "!=") {
        if ((isNumber(left) && isNumber(right)) || (left == right && left != "khali"))
            return "sachai";
    }
    else if (op == "aur" || op == "ya") {
        if (left == "sachai" && right == "sachai")
            return "sachai";
    }

    semanticError(n->line, "operator '" + op + "' cannot be used on " + left + " and " + right);
    return "error";
}

// Type of a UnaryOp or PostfixOp node, e.g.  nahi x,  -5,  i++
string typeOfUnary(Node* n) {
    string op = n->value;
    Node* inner = n->children[0];
    string t = typeOf(inner);

    if (t == "error")
        return "error";

    if (op == "nahi") {
        if (t == "sachai")
            return "sachai";
        semanticError(n->line, "'nahi' needs a sachai value, found " + t);
        return "error";
    }

    if (op == "-") {
        if (isNumber(t))
            return t;
        semanticError(n->line, "'-' needs a number, found " + t);
        return "error";
    }

    // ++ and --
    checkCanChange(inner);
    if (isNumber(t))
        return t;
    semanticError(n->line, "'" + op + "' needs a number, found " + t);
    return "error";
}

string typeOf(Node* n) {
    string t = n->type;

    if (t == "IntLit")    return "adad";
    if (t == "FloatLit")  return "ashariya";
    if (t == "CharLit")   return "harf";
    if (t == "StringLit") return "lafz";
    if (t == "BoolLit")   return "sachai";

    // a variable name
    if (t == "Id") {
        Symbol* s = lookup(n->value);
        if (s == nullptr) {
            semanticError(n->line, "'" + n->value + "' is not declared");
            return "error";
        }
        if (s->kind == "function" || s->kind == "method" || s->kind == "class") {
            semanticError(n->line, "'" + n->value + "' is a " + s->kind + ", not a variable");
            return "error";
        }
        return s->type;
    }

    if (t == "BinaryOp")
        return typeOfBinary(n);

    if (t == "UnaryOp" || t == "PostfixOp")
        return typeOfUnary(n);

    // x = value
    if (t == "Assign") {
        string target = typeOf(n->children[0]);
        string value = typeOf(n->children[1]);
        checkCanChange(n->children[0]);
        if (!canAssign(target, value))
            semanticError(n->line, "cannot assign " + value + " to " + target);
        return target;
    }

    // name(arguments)
    if (t == "Call") {
        Symbol* s = lookup(n->value);
        if (s == nullptr || (s->kind != "function" && s->kind != "method")) {
            if (s == nullptr)
                semanticError(n->line, "function '" + n->value + "' is not declared");
            else
                semanticError(n->line, "'" + n->value + "' is not a function");
            for (Node* arg : n->children)
                typeOf(arg);
            return "error";
        }
        Symbol func = *s;                        // copy it before checking the arguments
        checkArguments(n, 0, func.name, func.params);
        return func.type;
    }

    // object.field
    if (t == "Member") {
        string objType = typeOf(n->children[0]);
        if (objType == "error")
            return "error";
        if (!classes.count(objType)) {
            semanticError(n->line, "'.' can only be used on a class object, not on " + objType);
            return "error";
        }
        ClassInfo& c = classes[objType];
        if (c.fields.count(n->value))
            return c.fields[n->value].type;
        if (c.methods.count(n->value))
            semanticError(n->line, "'" + n->value + "' is a method: call it with ()");
        else
            semanticError(n->line, "class '" + objType + "' has no member '" + n->value + "'");
        return "error";
    }

    // object.method(arguments)   (children[0] = the object, the rest = arguments)
    if (t == "MethodCall") {
        string objType = typeOf(n->children[0]);
        if (objType != "error" && !classes.count(objType))
            semanticError(n->line, "'.' can only be used on a class object, not on " + objType);

        if (objType == "error" || !classes.count(objType)) {
            for (int i = 1; i < (int)n->children.size(); i++)
                typeOf(n->children[i]);
            return "error";
        }
        ClassInfo& c = classes[objType];
        if (!c.methods.count(n->value)) {
            semanticError(n->line, "class '" + objType + "' has no method '" + n->value + "'");
            return "error";
        }
        Symbol method = c.methods[n->value];
        checkArguments(n, 1, method.name, method.params);
        return method.type;
    }

    return "error";
}

// ---------------- Statements ----------------

void checkStatement(Node* n);

// kholo ... bnd kro  opens a new scope
void checkBlock(Node* block) {
    openScope();
    for (Node* s : block->children)
        checkStatement(s);
    closeScope();
}

// Conditions of agar, jab tak, har and karo...jab tak must be sachai
void checkCondition(Node* cond, string keyword) {
    string t = typeOf(cond);
    if (t != "sachai" && t != "error")
        semanticError(cond->line, "condition of '" + keyword + "' must be sachai, found " + t);
}

// VarDecl "adad sum" or ConstDecl "adad SECRET", with an optional value as child
void checkDeclaration(Node* n, string kind) {
    string type, name;
    splitTypeAndName(n->value, type, name);

    if (!isKnownType(type)) {
        semanticError(n->line, "unknown type '" + type + "'");
        type = "error";
    }

    // check the value BEFORE declaring, so "adad x = x;" is an error
    if (!n->children.empty()) {
        string valueType = typeOf(n->children[0]);
        if (!canAssign(type, valueType))
            semanticError(n->line, "cannot assign " + valueType + " to " + type + " '" + name + "'");
    }

    declare(name, kind, type, n->line);
}

// har ( start ; condition ; update ) body
void checkFor(Node* n) {
    openScope();                              // the loop variable lives only in the loop

    Node* start = n->children[0];
    Node* cond = n->children[1];
    Node* update = n->children[2];
    Node* body = n->children[3];

    if (start->type == "VarDecl")
        checkDeclaration(start, "variable");
    else if (start->type != "Empty")
        typeOf(start);

    if (cond->type != "Empty")
        checkCondition(cond, "har");

    if (update->type != "Empty")
        typeOf(update);

    loopDepth++;
    checkBlock(body);
    loopDepth--;

    closeScope();
}

// chuno (value) kholo  soorat ...: ...  baqi: ...  bnd kro
void checkSwitch(Node* n) {
    string t = typeOf(n->children[0]);
    if (t != "adad" && t != "harf" && t != "error") {
        semanticError(n->line, "'chuno' needs an adad or harf value, found " + t);
        t = "error";
    }

    set<string> seen;                         // soorat values already used
    switchDepth++;
    openScope();

    for (int i = 1; i < (int)n->children.size(); i++) {
        Node* part = n->children[i];          // a Case or the Default

        if (part->type == "Case") {
            string caseType = (part->value[0] == '\'') ? "harf" : "adad";
            if (t != "error" && caseType != t)
                semanticError(part->line, "soorat " + part->value + " is " + caseType + " but the chuno value is " + t);
            if (seen.count(part->value))
                semanticError(part->line, "soorat " + part->value + " is used twice");
            seen.insert(part->value);
        }

        for (Node* s : part->children)
            checkStatement(s);
    }

    closeScope();
    switchDepth--;
}

// wapis [value]
void checkReturn(Node* n) {
    if (currentReturnType == "") {
        semanticError(n->line, "'wapis' can only be used inside a function (use 'khatam' to end the program)");
        return;
    }

    if (currentReturnType == "khali") {
        if (!n->children.empty())
            semanticError(n->line, "a khali function cannot return a value");
        return;
    }

    if (n->children.empty()) {
        semanticError(n->line, "this function must return a value of type " + currentReturnType);
        return;
    }

    string t = typeOf(n->children[0]);
    if (!canAssign(currentReturnType, t))
        semanticError(n->line, "this function must return " + currentReturnType + ", found " + t);
}

void checkStatement(Node* n) {
    string t = n->type;

    if (t == "VarDecl") {
        checkDeclaration(n, "variable");
    }
    else if (t == "ConstDecl") {
        checkDeclaration(n, "constant");
    }
    else if (t == "Block") {
        checkBlock(n);
    }
    else if (t == "If") {
        checkCondition(n->children[0], "agar");
        checkBlock(n->children[1]);
        if (n->children.size() > 2)                       // Else part: another If or a Block
            checkStatement(n->children[2]->children[0]);
    }
    else if (t == "While") {
        checkCondition(n->children[0], "jab tak");
        loopDepth++;
        checkBlock(n->children[1]);
        loopDepth--;
    }
    else if (t == "DoWhile") {
        loopDepth++;
        checkBlock(n->children[0]);
        loopDepth--;
        checkCondition(n->children[1], "karo ... jab tak");
    }
    else if (t == "For") {
        checkFor(n);
    }
    else if (t == "Switch") {
        checkSwitch(n);
    }
    else if (t == "Print") {
        for (Node* value : n->children) {
            if (typeOf(value) == "khali")
                semanticError(value->line, "a khali function has no value to print");
        }
    }
    else if (t == "Input") {
        typeOf(n->children[0]);
        checkCanChange(n->children[0]);
    }
    else if (t == "Return") {
        checkReturn(n);
    }
    else if (t == "Break") {
        if (loopDepth == 0 && switchDepth == 0)
            semanticError(n->line, "'ruko' can only be used inside a loop or chuno");
    }
    else if (t == "Continue") {
        if (loopDepth == 0)
            semanticError(n->line, "'aagay' can only be used inside a loop");
    }
    else if (t == "Exit") {
        // khatam; nothing to check
    }
    else {
        typeOf(n);                                        // expression statement, e.g. x = 5;
    }
}

// ---------------- Functions and classes ----------------

// Is there a 'wapis' anywhere inside this node?
bool hasReturn(Node* n) {
    if (n->type == "Return")
        return true;
    for (Node* c : n->children) {
        if (hasReturn(c))
            return true;
    }
    return false;
}

// Check the parameters and body of a function or method.
// Parameters and the body share one scope, like in C++.
void checkFunctionBody(Node* func, string returnType, string name) {
    Node* params = func->children[0];
    Node* body = func->children[1];

    openScope();
    for (Node* p : params->children) {
        string pType, pName;
        splitTypeAndName(p->value, pType, pName);
        if (!isKnownType(pType)) {
            semanticError(p->line, "unknown type '" + pType + "'");
            pType = "error";
        }
        declare(pName, "parameter", pType, p->line);
    }

    currentReturnType = returnType;
    for (Node* s : body->children)
        checkStatement(s);
    currentReturnType = "";

    if (returnType != "khali" && !hasReturn(body))
        semanticError(func->line, "function '" + name + "' must return a value of type " + returnType);

    closeScope();
}

// kaam adad add(adad a, adad b) kholo ... bnd kro
void checkFunction(Node* n) {
    string returnType, name;
    splitTypeAndName(n->value, returnType, name);

    if (returnType != "khali" && !isKnownType(returnType)) {
        semanticError(n->line, "unknown return type '" + returnType + "'");
        returnType = "error";
    }

    // declared BEFORE its body is checked, so a function can call itself
    declare(name, "function", returnType, n->line, getParamTypes(n->children[0]));
    checkFunctionBody(n, returnType, name);
}

// jamaat Rectangle kholo  (fields and methods)  bnd kro;
void checkClass(Node* n) {
    string className = n->value;
    declare(className, "class", className, n->line);
    classes[className] = ClassInfo();

    // Step 1: collect the fields and method headers
    for (Node* m : n->children) {
        string type, name;
        splitTypeAndName(m->value, type, name);
        ClassInfo& c = classes[className];

        if (c.fields.count(name) || c.methods.count(name)) {
            semanticError(m->line, "'" + name + "' is already a member of class '" + className + "'");
            continue;
        }

        Symbol s;
        s.name = name;
        s.type = type;
        s.scope = currentScope() + 1;
        s.line = m->line;

        if (m->type == "VarDecl") {
            if (!isKnownType(type)) {
                semanticError(m->line, "unknown type '" + type + "'");
                s.type = "error";
            }
            if (!m->children.empty()) {
                string valueType = typeOf(m->children[0]);
                if (!canAssign(s.type, valueType))
                    semanticError(m->line, "cannot assign " + valueType + " to " + s.type + " '" + name + "'");
            }
            s.kind = "field";
            c.fields[name] = s;
        }
        else {
            if (type != "khali" && !isKnownType(type)) {
                semanticError(m->line, "unknown return type '" + type + "'");
                s.type = "error";
            }
            s.kind = "method";
            s.params = getParamTypes(m->children[0]);
            c.methods[name] = s;
        }
        allSymbols.push_back(s);
    }

    // Step 2: check each method; inside it, fields and methods are visible by name
    for (Node* m : n->children) {
        if (m->type != "Function")
            continue;

        string type, name;
        splitTypeAndName(m->value, type, name);

        openScope();
        for (auto& f : classes[className].fields)
            scopes.back()[f.first] = f.second;
        for (auto& f : classes[className].methods)
            scopes.back()[f.first] = f.second;

        checkFunctionBody(m, classes[className].methods[name].type, name);
        closeScope();
    }
}

// Program: constants, functions and classes, then the main block
void checkProgram(Node* root) {
    openScope();                                         // global scope (scope 0)

    for (Node* part : root->children) {
        if (part->type == "ConstDecl")
            checkDeclaration(part, "constant");
        else if (part->type == "Function")
            checkFunction(part);
        else if (part->type == "Class")
            checkClass(part);
        else if (part->type == "MainBlock")
            checkBlock(part);
    }

    closeScope();
}

// ---------------- Reading the .ast file ----------------
// Each line looks like:   "    VarDecl adad marks  (line 2)"
// 2 spaces of indentation = one level deeper in the tree.

Node* readAst(string fileName) {
    ifstream file(fileName);
    if (!file) {
        cout << "Cannot open " << fileName << " (run the parser first)\n";
        exit(1);
    }

    Node* root = nullptr;
    vector<Node*> path;                // path[d] = the latest node at depth d
    string row;

    while (getline(file, row)) {
        if (row.empty())
            continue;

        int spaces = 0;
        while (spaces < (int)row.size() && row[spaces] == ' ')
            spaces++;
        int depth = spaces / 2;
        string text = row.substr(spaces);

        Node* n = new Node;
        n->line = 0;

        // take the "(line N)" off the end
        size_t mark = text.rfind("  (line ");
        if (mark != string::npos) {
            n->line = stoi(text.substr(mark + 8));
            text = text.substr(0, mark);
        }

        // first word = type, the rest = value
        size_t space = text.find(' ');
        if (space == string::npos) {
            n->type = text;
            n->value = "";
        } else {
            n->type = text.substr(0, space);
            n->value = text.substr(space + 1);
        }

        if (depth == 0)
            root = n;
        else
            path[depth - 1]->children.push_back(n);

        path.resize(depth);
        path.push_back(n);
    }
    return root;
}

// ---------------- Writing the .sym file ----------------
// One symbol per line (Section 4.3):  NAME  KIND  TYPE  SCOPE  LINE  PARAMS

void writeSymbols(string fileName) {
    ofstream out(fileName);
    out << left << setw(14) << "NAME" << setw(11) << "KIND" << setw(11) << "TYPE"
        << setw(7) << "SCOPE" << setw(6) << "LINE" << "PARAMS\n";

    for (const Symbol& s : allSymbols) {
        string params = "-";
        if (s.kind == "function" || s.kind == "method") {
            params = "";
            for (int i = 0; i < (int)s.params.size(); i++) {
                if (i > 0) params += ", ";
                params += s.params[i];
            }
            if (params == "") params = "(none)";
        }
        out << left << setw(14) << s.name << setw(11) << s.kind << setw(11) << s.type
            << setw(7) << s.scope << setw(6) << s.line << params << "\n";
    }
}

// ---------------- Main ----------------

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: semantic program.citu\n";
        return 1;
    }

    string fileName = argv[1];
    string baseName = fileName.substr(0, fileName.rfind('.'));

    // Do not run if the lexer or parser found errors
    ifstream oldErr(baseName + ".err");
    string firstLine;
    if (oldErr && getline(oldErr, firstLine) &&
        (firstLine.find("[LEXER]") == 0 || firstLine.find("[PARSER]") == 0)) {
        cout << "Errors found in " << baseName << ".err. Fix them first.\n";
        return 1;
    }
    oldErr.close();

    Node* root = readAst(baseName + ".ast");
    if (root == nullptr) {
        cout << baseName << ".ast is empty (run the parser first)\n";
        return 1;
    }

    checkProgram(root);

    writeSymbols(baseName + ".sym");

    ofstream err(baseName + ".err");
    for (const string& e : errors)
        err << e << "\n";

    cout << allSymbols.size() << " symbols written to " << baseName << ".sym\n";
    if (errors.empty()) {
        cout << "No semantic errors.\n";
        return 0;
    }
    cout << errors.size() << " semantic error(s) written to " << baseName << ".err:\n";
    for (const string& e : errors)
        cout << "  " << e << "\n";
    return 1;
}