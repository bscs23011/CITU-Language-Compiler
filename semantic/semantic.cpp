#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>
#include <map>
#include <cstdlib>
using namespace std;

struct Node {
    string type;
    string value;
    int line;
    vector<Node*> children;
};

struct Symbol {
    string name;
    string kind;
    string type;
    int scope;
    int line;
    vector<string> params; // Parameter types.
};

struct ClassInfo {
    map<string, Symbol> fields;
    map<string, Symbol> methods;
};

vector< map<string, Symbol> > scopes;
vector<Symbol> allSymbols;
map<string, ClassInfo> classes;
vector<string> errors;

void semanticError(int line, string message) {
    errors.push_back("[SEMANTIC] line " + to_string(line) + ": " + message);
}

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

void openScope() {
    scopes.push_back(map<string, Symbol>());
}

void closeScope() {
    scopes.pop_back();
}

int currentScope() {
    return scopes.size() - 1;
}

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

Symbol* lookup(string name) {
    for (int i = scopes.size() - 1; i >= 0; i--) {
        if (scopes[i].count(name))
            return &scopes[i][name];
    }
    return nullptr;
}

vector<string> getParamTypes(Node* params) {
    vector<string> types;
    for (Node* p : params->children) {
        string type, name;
        splitTypeAndName(p->value, type, name);
        types.push_back(type);
    }
    return types;
}

void checkExpression(Node* n) {
    if (n->type == "Id") {
        Symbol* s = lookup(n->value);
        if (s == nullptr)
            semanticError(n->line, "'" + n->value + "' is not declared");
        else if (s->kind == "function" || s->kind == "method" || s->kind == "class")
            semanticError(n->line, "'" + n->value + "' is a " + s->kind + ", not a variable");
        return;
    }

    if (n->type == "Call") {
        Symbol* s = lookup(n->value);
        if (s == nullptr)
            semanticError(n->line, "function '" + n->value + "' is not declared");
        else if (s->kind != "function" && s->kind != "method")
            semanticError(n->line, "'" + n->value + "' is not a function");
    }

    if (n->type == "Member") {
        checkExpression(n->children[0]);
        return;
    }

    for (Node* c : n->children)
        checkExpression(c);
}

void checkStatement(Node* n);

void checkBlock(Node* block) {
    openScope();
    for (Node* s : block->children)
        checkStatement(s);
    closeScope();
}

void checkDeclaration(Node* n, string kind) {
    string type, name;
    splitTypeAndName(n->value, type, name);

    if (!isKnownType(type)) {
        semanticError(n->line, "unknown type '" + type + "'");
        type = "error";
    }

    if (!n->children.empty())
        checkExpression(n->children[0]);

    declare(name, kind, type, n->line);
}

void checkFor(Node* n) {
    openScope(); // The loop variable is local to the loop.

    Node* start = n->children[0];
    Node* cond = n->children[1];
    Node* update = n->children[2];
    Node* body = n->children[3];

    if (start->type == "VarDecl")
        checkDeclaration(start, "variable");
    else if (start->type != "Empty")
        checkExpression(start);

    if (cond->type != "Empty")
        checkExpression(cond);

    if (update->type != "Empty")
        checkExpression(update);

    checkBlock(body);

    closeScope();
}

void checkSwitch(Node* n) {
    checkExpression(n->children[0]);
    openScope();
    for (int i = 1; i < (int)n->children.size(); i++) {
        for (Node* s : n->children[i]->children)
            checkStatement(s);
    }
    closeScope();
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
        checkExpression(n->children[0]);
        checkBlock(n->children[1]);
        if (n->children.size() > 2)
            checkStatement(n->children[2]->children[0]);
    }
    else if (t == "While") {
        checkExpression(n->children[0]);
        checkBlock(n->children[1]);
    }
    else if (t == "DoWhile") {
        checkBlock(n->children[0]);
        checkExpression(n->children[1]);
    }
    else if (t == "For") {
        checkFor(n);
    }
    else if (t == "Switch") {
        checkSwitch(n);
    }
    else if (t == "Print" || t == "Input" || t == "Return") {
        for (Node* c : n->children)
            checkExpression(c);
    }
    else if (t == "Break" || t == "Continue" || t == "Exit") {
        // These statements have no expressions to validate.
    }
    else {
        checkExpression(n);
    }
}

// Parameters and the function body share a scope.
void checkFunctionBody(Node* func) {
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

    for (Node* s : body->children)
        checkStatement(s);

    closeScope();
}

void checkFunction(Node* n) {
    string returnType, name;
    splitTypeAndName(n->value, returnType, name);

    if (returnType != "khali" && !isKnownType(returnType)) {
        semanticError(n->line, "unknown return type '" + returnType + "'");
        returnType = "error";
    }

    // Declare first so the function can call itself.
    declare(name, "function", returnType, n->line, getParamTypes(n->children[0]));
    checkFunctionBody(n);
}

void checkClass(Node* n) {
    string className = n->value;
    declare(className, "class", className, n->line);
    classes[className] = ClassInfo();

    // Collect members before checking bodies so methods can reference each other.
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
            if (!m->children.empty())
                checkExpression(m->children[0]);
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

    for (Node* m : n->children) {
        if (m->type != "Function")
            continue;

        openScope();
        for (auto& f : classes[className].fields)
            scopes.back()[f.first] = f.second;
        for (auto& f : classes[className].methods)
            scopes.back()[f.first] = f.second;

        checkFunctionBody(m);
        closeScope();
    }
}

void checkProgram(Node* root) {
    openScope();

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

Node* readAst(string fileName) {
    ifstream file(fileName);
    if (!file) {
        cout << "Cannot open " << fileName << " (run the parser first)\n";
        exit(1);
    }

    Node* root = nullptr;
    vector<Node*> path;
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

        size_t mark = text.rfind("  (line ");
        if (mark != string::npos) {
            n->line = stoi(text.substr(mark + 8));
            text = text.substr(0, mark);
        }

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

// Output columns: NAME KIND TYPE SCOPE LINE PARAMS.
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

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: semantic program.citu\n";
        return 1;
    }

    string fileName = argv[1];
    string baseName = fileName.substr(0, fileName.rfind('.'));

    // Preserve lexer/parser errors instead of overwriting them.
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