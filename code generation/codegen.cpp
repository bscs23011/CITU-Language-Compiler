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

