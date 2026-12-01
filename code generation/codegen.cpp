#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstdlib>
using namespace std;

struct Node {
    string type;
    string value;
    int line;
    vector<Node*> children;
};

vector<string> code;
int tempCount = 0;
int labelCount = 0;

vector<string> breakLabels;
vector<string> continueLabels;

string newTemp() {
    tempCount++;
    return "t" + to_string(tempCount);
}

string newLabel() {
    labelCount++;
    return "L" + to_string(labelCount);
}

void emit(string instruction) {
    code.push_back(instruction);
}

void splitTypeAndName(string value, string& type, string& name) {
    size_t space = value.find(' ');
    type = value.substr(0, space);
    name = value.substr(space + 1);
}

string genExpr(Node* n);

string genCall(Node* n, bool wantResult) {
    string name;
    int firstArg;

    if (n->type == "MethodCall") {
        name = genExpr(n->children[0]) + "." + n->value;
        firstArg = 1;
    } else {
        name = n->value;
        firstArg = 0;
    }

    vector<string> args;
    for (int i = firstArg; i < (int)n->children.size(); i++)
        args.push_back(genExpr(n->children[i]));

    for (string a : args)
        emit("PARAM " + a);

    string call = "CALL " + name + ", " + to_string(args.size());
    if (!wantResult) {
        emit(call);
        return "";
    }
    string t = newTemp();
    emit(t + " = " + call);
    return t;
}

string genExpr(Node* n) {
    string t = n->type;

    if (t == "IntLit" || t == "FloatLit" || t == "CharLit" ||
        t == "StringLit" || t == "BoolLit" || t == "Id")
        return n->value;

    if (t == "Member")
        return genExpr(n->children[0]) + "." + n->value;

    if (t == "BinaryOp") {
        string left = genExpr(n->children[0]);
        string right = genExpr(n->children[1]);
        string result = newTemp();
        emit(result + " = " + left + " " + n->value + " " + right);
        return result;
    }

    if (t == "UnaryOp") {
        string op = n->value;
        string inner = genExpr(n->children[0]);

        if (op == "++" || op == "--") {
            emit(inner + " = " + inner + " " + op.substr(0, 1) + " 1");
            return inner;
        }

        string result = newTemp();
        emit(result + " = " + op + " " + inner);
        return result;
    }

    if (t == "PostfixOp") {
        string inner = genExpr(n->children[0]);
        string result = newTemp();
        emit(result + " = " + inner);
        emit(inner + " = " + inner + " " + n->value.substr(0, 1) + " 1");
        return result;
    }

    if (t == "Assign") {
        string value = genExpr(n->children[1]);
        string target = genExpr(n->children[0]);
        emit(target + " = " + value);
        return target;
    }

    if (t == "Call" || t == "MethodCall")
        return genCall(n, true);

    return "";
}

void genStatement(Node* n);

void genBlock(Node* block) {
    for (Node* s : block->children)
        genStatement(s);
}

void genDeclaration(Node* n) {
    string type, name;
    splitTypeAndName(n->value, type, name);
    emit("DECL " + name + " " + type);

    if (!n->children.empty()) {
        string value = genExpr(n->children[0]);
        emit(name + " = " + value);
    }
}

void genIf(Node* n) {
    string elseLabel = newLabel();
    string endLabel = newLabel();

    string cond = genExpr(n->children[0]);
    emit("IFFALSE " + cond + " GOTO " + elseLabel);
    genBlock(n->children[1]);
    emit("GOTO " + endLabel);

    emit("LABEL " + elseLabel);
    if (n->children.size() > 2) {
        Node* elsePart = n->children[2]->children[0];
        genStatement(elsePart);
    }
    emit("LABEL " + endLabel);
}

void genWhile(Node* n) {
    string startLabel = newLabel();
    string endLabel = newLabel();

    emit("LABEL " + startLabel);
    string cond = genExpr(n->children[0]);
    emit("IFFALSE " + cond + " GOTO " + endLabel);

    breakLabels.push_back(endLabel);
    continueLabels.push_back(startLabel);
    genBlock(n->children[1]);
    breakLabels.pop_back();
    continueLabels.pop_back();

    emit("GOTO " + startLabel);
    emit("LABEL " + endLabel);
}

void genFor(Node* n) {
    Node* start = n->children[0];
    Node* cond = n->children[1];
    Node* update = n->children[2];
    Node* body = n->children[3];

    string startLabel = newLabel();
    string nextLabel = newLabel();
    string endLabel = newLabel();

    if (start->type == "VarDecl")
        genDeclaration(start);
    else if (start->type != "Empty")
        genExpr(start);

    emit("LABEL " + startLabel);
    if (cond->type != "Empty") {
        string c = genExpr(cond);
        emit("IFFALSE " + c + " GOTO " + endLabel);
    }

    breakLabels.push_back(endLabel);
    continueLabels.push_back(nextLabel);
    genBlock(body);
    breakLabels.pop_back();
    continueLabels.pop_back();

    emit("LABEL " + nextLabel);
    if (update->type != "Empty")
        genExpr(update);
    emit("GOTO " + startLabel);
    emit("LABEL " + endLabel);
}

void genDoWhile(Node* n) {
    string startLabel = newLabel();
    string nextLabel = newLabel();
    string endLabel = newLabel();

    emit("LABEL " + startLabel);

    breakLabels.push_back(endLabel);
    continueLabels.push_back(nextLabel);
    genBlock(n->children[0]);
    breakLabels.pop_back();
    continueLabels.pop_back();

    emit("LABEL " + nextLabel);
    string cond = genExpr(n->children[1]);
    emit("IFFALSE " + cond + " GOTO " + endLabel);
    emit("GOTO " + startLabel);
    emit("LABEL " + endLabel);
}

void genSwitch(Node* n) {
    string value = genExpr(n->children[0]);
    string endLabel = newLabel();

    vector<string> bodyLabels;
    string defaultLabel = endLabel;
    for (int i = 1; i < (int)n->children.size(); i++) {
        string label = newLabel();
        bodyLabels.push_back(label);
        if (n->children[i]->type == "Default")
            defaultLabel = label;
    }

    for (int i = 1; i < (int)n->children.size(); i++) {
        Node* part = n->children[i];
        if (part->type != "Case")
            continue;
        string test = newTemp();
        string nextTest = newLabel();
        emit(test + " = " + value + " == " + part->value);
        emit("IFFALSE " + test + " GOTO " + nextTest);
        emit("GOTO " + bodyLabels[i - 1]);
        emit("LABEL " + nextTest);
    }
    emit("GOTO " + defaultLabel);

    breakLabels.push_back(endLabel);
    for (int i = 1; i < (int)n->children.size(); i++) {
        emit("LABEL " + bodyLabels[i - 1]);
        for (Node* s : n->children[i]->children)
            genStatement(s);
    }
    breakLabels.pop_back();

    emit("LABEL " + endLabel);
}

void genStatement(Node* n) {
    string t = n->type;

    if (t == "VarDecl" || t == "ConstDecl") {
        genDeclaration(n);
    }
    else if (t == "Block") {
        genBlock(n);
    }
    else if (t == "If") {
        genIf(n);
    }
    else if (t == "While") {
        genWhile(n);
    }
    else if (t == "For") {
        genFor(n);
    }
    else if (t == "DoWhile") {
        genDoWhile(n);
    }
    else if (t == "Switch") {
        genSwitch(n);
    }
    else if (t == "Print") {
        for (Node* value : n->children)
            emit("PRINT " + genExpr(value));
    }
    else if (t == "Input") {
        emit("READ " + genExpr(n->children[0]));
    }
    else if (t == "Return") {
        if (n->children.empty())
            emit("RETURN");
        else
            emit("RETURN " + genExpr(n->children[0]));
    }
    else if (t == "Break") {
        emit("GOTO " + breakLabels.back());
    }
    else if (t == "Continue") {
        emit("GOTO " + continueLabels.back());
    }
    else if (t == "Exit") {
        emit("EXIT");
    }
    else if (t == "Call" || t == "MethodCall") {
        genCall(n, false);
    }
    else {
        genExpr(n);
    }
}

void genFunction(Node* n, string prefix) {
    string returnType, name;
    splitTypeAndName(n->value, returnType, name);
    name = prefix + name;

    string params = "";
    for (Node* p : n->children[0]->children) {
        string pType, pName;
        splitTypeAndName(p->value, pType, pName);
        if (params != "")
            params += ", ";
        params += pName;
    }

    emit("FUNC " + name + "(" + params + ")");
    genBlock(n->children[1]);
    emit("ENDFUNC " + name);
}

void genClass(Node* n) {
    emit("CLASS " + n->value);
    for (Node* member : n->children) {
        if (member->type == "VarDecl")
            genDeclaration(member);
        else
            genFunction(member, n->value + ".");
    }
    emit("ENDCLASS " + n->value);
}

void genProgram(Node* root) {
    for (Node* part : root->children) {
        if (part->type == "ConstDecl")
            genDeclaration(part);
        else if (part->type == "Function")
            genFunction(part, "");
        else if (part->type == "Class")
            genClass(part);
        else if (part->type == "MainBlock") {
            emit("FUNC main()");
            genBlock(part);
            if (code.back() != "EXIT")
                emit("EXIT");
            emit("ENDFUNC main");
        }
    }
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

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: codegen program.citu\n";
        return 1;
    }

    string fileName = argv[1];
    string baseName = fileName.substr(0, fileName.rfind('.'));

    ifstream oldErr(baseName + ".err");
    string firstLine;
    if (oldErr && getline(oldErr, firstLine) && firstLine != "") {
        cout << "Errors found in " << baseName << ".err. Fix them first.\n";
        return 1;
    }
    oldErr.close();

    Node* root = readAst(baseName + ".ast");
    if (root == nullptr) {
        cout << baseName << ".ast is empty (run the parser first)\n";
        return 1;
    }

    genProgram(root);

    ofstream out(baseName + ".tac");
    for (const string& instruction : code)
        out << instruction << "\n";

    cout << code.size() << " instructions written to " << baseName << ".tac\n";
    return 0;
}