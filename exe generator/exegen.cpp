

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
using namespace std;


// One TAC instruction, split into its parts (same as in the optimizer)
struct Instr {
    string kind;   
    string dest;  
    string a;      
    string op;     
    string b;      
};

// One function or method found in the TAC
struct Function {
    string name;              
    string className;        
    vector<string> params;
    vector<Instr> body;
};

// One class found in the TAC
struct ClassDef {
    string name;
    vector<pair<string, string>> fields;    // name, type
    vector<Instr> fieldInit;                // field values set when an object is made
    vector<Function> methods;
};

vector<pair<string, string>> globals;       // global constants: name, type
vector<Instr> globalInit;                   // instructions that give them their values
vector<Function> functions;
vector<ClassDef> classes;
set<string> classNames;

set<string> defined;                        
set<string> needed;                         

// Split a line into words, keeping "string literals" and 'c' together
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
    vector<string> w = tokenize(line);

    if (w.size() >= 3 && w[1] == "=") {
        in.dest = w[0];
        if (w[2] == "CALL")       { in.kind = "call";   in.a = removeComma(w[3]); in.b = w[4]; }
        else if (w.size() == 3)   { in.kind = "copy";   in.a = w[2]; }
        else if (w.size() == 4)   { in.kind = "unary";  in.op = w[2]; in.a = w[3]; }
        else                      { in.kind = "binary"; in.a = w[2]; in.op = w[3]; in.b = w[4]; }
    }
    else if (w[0] == "LABEL")   { in.kind = "label";   in.a = w[1]; }
    else if (w[0] == "GOTO")    { in.kind = "goto";    in.a = w[1]; }
    else if (w[0] == "IFFALSE") { in.kind = "iffalse"; in.a = w[1]; in.b = w[3]; }
    else if (w[0] == "PRINT")   { in.kind = "print";   in.a = w[1]; }
    else if (w[0] == "READ")    { in.kind = "read";    in.a = w[1]; }
    else if (w[0] == "PARAM")   { in.kind = "param";   in.a = w[1]; }
    else if (w[0] == "RETURN")  { in.kind = "return";  in.a = (w.size() > 1) ? w[1] : ""; }
    else if (w[0] == "CALL")    { in.kind = "call";    in.a = removeComma(w[1]); in.b = w[2]; }
    else if (w[0] == "DECL")    { in.kind = "decl";    in.a = w[1]; in.b = w[2]; }
    else if (w[0] == "EXIT")    { in.kind = "exit"; }
    else                        { in.kind = "unknown"; in.a = line; }
    return in;
}

// "FUNC Rectangle.area(a, b)"  ->  className = Rectangle, name = area, params = a, b
Function parseFuncLine(string line) {
    Function f;
    size_t open = line.find('('), close = line.find(')');
    string fullName = line.substr(5, open - 5);

    size_t dot = fullName.find('.');
    if (dot == string::npos) {
        f.name = fullName;
    } else {
        f.className = fullName.substr(0, dot);
        f.name = fullName.substr(dot + 1);
    }

    stringstream params(line.substr(open + 1, close - open - 1));
    string p;
    while (getline(params, p, ',')) {
        p.erase(0, p.find_first_not_of(' '));
        if (p != "")
            f.params.push_back(p);
    }
    return f;
}

// Sort every line into globals, classes and functions
void readTac(string fileName) {
    ifstream file(fileName);
    string line;
    Function* currentFunction = nullptr;
    ClassDef* currentClass = nullptr;

    while (getline(file, line)) {
        if (line == "")
            continue;
        string first = tokenize(line)[0];

        if (first == "CLASS") {
            classes.push_back(ClassDef());
            currentClass = &classes.back();
            currentClass->name = line.substr(6);
            classNames.insert(currentClass->name);
        }
        else if (first == "ENDCLASS") {
            currentClass = nullptr;
        }
        else if (first == "FUNC") {
            Function f = parseFuncLine(line);
            if (currentClass != nullptr) {
                currentClass->methods.push_back(f);
                currentFunction = &currentClass->methods.back();
            } else {
                functions.push_back(f);
                currentFunction = &functions.back();
            }
        }
        else if (first == "ENDFUNC") {
            currentFunction = nullptr;
        }
        else {
            Instr in = parse(line);
            if (currentFunction != nullptr)
                currentFunction->body.push_back(in);
            else if (currentClass != nullptr && in.kind == "decl")
                currentClass->fields.push_back({in.a, in.b});
            else if (currentClass != nullptr)
                currentClass->fieldInit.push_back(in);
            else if (in.kind == "decl")
                globals.push_back({in.a, in.b});
            else
                globalInit.push_back(in);
        }
    }
}

// ---------------- Names and values in the target code ----------------
// Every Citu name gets a prefix, so a Citu variable called "int" or "new"
// can never clash with a C++ keyword:
//   variables  v_marks      functions  f_add      classes  C_Rectangle

set<string> declaredNames;                  // every DECL'd or parameter name in the program

bool isTemp(string s) {
    if (s.size() < 2 || s[0] != 't' || declaredNames.count(s))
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
    return isInt(s.substr(0, dot)) && isInt(s.substr(dot + 1));
}

// A TAC operand in the target code
//   t1 -> t1     5 -> Value(5LL)     "hi" -> Value("hi")     sach -> Value(true)
//   marks -> v_marks     r.width -> v_r.v_width
string val(string s) {
    if (isTemp(s))                      return s;
    if (isInt(s))                       return "Value(" + s + "LL)";
    if (isFloat(s))                     return "Value(" + s + ")";
    if (s[0] == '"' || s[0] == '\'')    return "Value(" + s + ")";
    if (s == "sach")                    return "Value(true)";
    if (s == "jhoot")                   return "Value(false)";

    string result = "", part;
    stringstream parts(s);
    while (getline(parts, part, '.')) {
        if (result != "")
            result += ".";
        result += "v_" + part;
    }
    return result;
}

// The C++ type of a declared Citu variable
string cppType(string citutype) {
    if (classNames.count(citutype))
        return "C_" + citutype;
    return "Value";
}

// The starting value of a declared variable
string startValue(string citutype) {
    if (classNames.count(citutype))
        return "C_" + citutype + "()";
    return "Value::make(\"" + citutype + "\")";
}

// ---------------- Translating instructions ----------------

// Variables declared in the function being translated (name -> Citu type)
map<string, string> localTypes;
string currentClass = "";
vector<string> pendingParams;               // PARAM values waiting for their CALL

// The function a CALL goes to, as a symbol name and as target code
//   "add"      ->  symbol add,             code f_add
//   "r.area"   ->  symbol Rectangle.area,  code v_r.f_area
void callTarget(string name, string& symbol, string& target) {
    size_t dot = name.rfind('.');
    if (dot == string::npos) {
        target = "f_" + name;
        symbol = name;
        // a method calling another method of its own class
        for (ClassDef& c : classes)
            if (c.name == currentClass)
                for (Function& m : c.methods)
                    if (m.name == name)
                        symbol = currentClass + "." + name;
        return;
    }

    string object = name.substr(0, dot), method = name.substr(dot + 1);
    target = val(object) + ".f_" + method;

    string objectType = "";
    if (localTypes.count(object))
        objectType = localTypes[object];
    for (auto& g : globals)
        if (objectType == "" && g.first == object)
            objectType = g.second;
    symbol = objectType + "." + method;
}

string translate(const Instr& in, bool isMain) {
    string k = in.kind;

    if (k == "label")
        return in.a + ": ;";
    if (k == "goto")
        return "goto " + in.a + ";";
    if (k == "iffalse") {
        needed.insert("citu_truth");
        return "if (!citu_truth(" + val(in.a) + ")) goto " + in.b + ";";
    }
    if (k == "copy")
        return val(in.dest) + " = " + val(in.a) + ";";
    if (k == "unary") {
        if (in.op == "nahi") {
            needed.insert("citu_not");
            return val(in.dest) + " = citu_not(" + val(in.a) + ");";
        }
        return val(in.dest) + " = -" + val(in.a) + ";";
    }
    if (k == "binary") {
        if (in.op == "aur") {
            needed.insert("citu_and");
            return val(in.dest) + " = citu_and(" + val(in.a) + ", " + val(in.b) + ");";
        }
        if (in.op == "ya") {
            needed.insert("citu_or");
            return val(in.dest) + " = citu_or(" + val(in.a) + ", " + val(in.b) + ");";
        }
        return val(in.dest) + " = " + val(in.a) + " " + in.op + " " + val(in.b) + ";";
    }
    if (k == "param") {
        pendingParams.push_back(val(in.a));
        return "";
    }
    if (k == "call") {
        int count = stoi(in.b);
        string args = "";
        for (int i = pendingParams.size() - count; i < (int)pendingParams.size(); i++) {
            if (args != "")
                args += ", ";
            args += pendingParams[i];
        }
        pendingParams.resize(pendingParams.size() - count);

        string symbol, target;
        callTarget(in.a, symbol, target);
        needed.insert(symbol);

        string call = target + "(" + args + ")";
        if (in.dest == "")
            return call + ";";
        return val(in.dest) + " = " + call + ";";
    }
    if (k == "print") {
        needed.insert("citu_print");
        return "citu_print(" + val(in.a) + ");";
    }
    if (k == "read") {
        needed.insert("citu_read");
        return "citu_read(" + val(in.a) + ");";
    }
    if (k == "return") {
        if (isMain)
            return "return 0;";
        if (in.a == "")
            return "return Value();";
        return "return " + val(in.a) + ";";
    }
    if (k == "decl")
        return val(in.a) + " = " + startValue(in.b) + ";";
    if (k == "exit") {
        needed.insert("citu_exit");
        return "citu_exit();";
    }
    return "// " + in.a;
}

// The temporaries used in a list of instructions
set<string> tempsIn(const vector<Instr>& list) {
    set<string> temps;
    for (const Instr& in : list) {
        if (isTemp(in.dest)) temps.insert(in.dest);
        if (in.kind != "label" && in.kind != "goto" && in.kind != "call" && in.kind != "decl" && isTemp(in.a))
            temps.insert(in.a);
        if ((in.kind == "binary") && isTemp(in.b))
            temps.insert(in.b);
    }
    return temps;
}

// Declare temporaries and local variables at the top of a function body,
// so no "goto" ever jumps over a declaration (C++ does not allow that).
void writeLocals(ofstream& out, const vector<Instr>& body, const vector<string>& params, string indent) {
    set<string> temps = tempsIn(body);
    if (!temps.empty()) {
        out << indent << "Value";
        bool first = true;
        for (const string& t : temps) {
            out << (first ? " " : ", ") << t;
            first = false;
        }
        out << ";\n";
    }

    set<string> done(params.begin(), params.end());
    for (const Instr& in : body) {
        if (in.kind == "decl" && !done.count(in.a)) {
            out << indent << cppType(in.b) << " v_" << in.a << ";\n";
            done.insert(in.a);
        }
    }
}

// Write the body of a function or method
void writeBody(ofstream& out, const vector<Instr>& body, bool isMain, string indent) {
    for (const Instr& in : body) {
        if (in.kind == "decl")
            localTypes[in.a] = in.b;
        string line = translate(in, isMain);
        if (line == "")
            continue;
        if (in.kind == "label")
            out << indent.substr(0, indent.size() - 2) << line << "\n";   // labels stick out a little
        else
            out << indent << line << "\n";
    }
}

string paramList(const vector<string>& params) {
    string list = "";
    for (const string& p : params) {
        if (list != "")
            list += ", ";
        list += "Value v_" + p;
    }
    return list;
}

// ---------------- Writing the target code ----------------

void writeTarget(string fileName, string tacName) {
    ofstream out(fileName);
    out << "// Target code generated by the Citu exe generator from " << tacName << "\n";
    out << "#include \"citu_runtime.h\"\n\n";
    needed.insert("Value");

    // 1. global constants
    if (!globals.empty()) {
        out << "// ---- global constants ----\n";
        for (auto& g : globals)
            out << cppType(g.second) << " v_" << g.first << ";\n";
        out << "\n";
    }

    // 2. function prototypes, so functions can call each other in any order
    out << "// ---- function prototypes ----\n";
    for (Function& f : functions)
        if (f.name != "main")
            out << "Value f_" << f.name << "(" << paramList(f.params) << ");\n";
    out << "\n";

    // 3. classes
    for (ClassDef& c : classes) {
        out << "// ---- class " << c.name << " ----\n";
        out << "struct C_" << c.name << " {\n";
        for (auto& field : c.fields)
            out << "    " << cppType(field.second) << " v_" << field.first << ";\n";

        // constructor: gives every field its starting value
        out << "\n    C_" << c.name << "() {\n";
        localTypes.clear();
        currentClass = c.name;
        writeLocals(out, c.fieldInit, {}, "        ");
        for (auto& field : c.fields)
            out << "        v_" << field.first << " = " << startValue(field.second) << ";\n";
        writeBody(out, c.fieldInit, false, "        ");
        out << "    }\n";

        for (Function& m : c.methods) {
            defined.insert(c.name + "." + m.name);
            localTypes.clear();
            out << "\n    Value f_" << m.name << "(" << paramList(m.params) << ") {\n";
            writeLocals(out, m.body, m.params, "        ");
            writeBody(out, m.body, false, "        ");
            out << "        return Value();\n";
            out << "    }\n";
        }
        out << "};\n\n";
        currentClass = "";
    }

    // 4. global initialisation (runs at the start of main)
    out << "// ---- global initialisation ----\n";
    out << "void citu_init_globals() {\n";
    localTypes.clear();
    writeLocals(out, globalInit, {}, "    ");
    for (auto& g : globals)
        out << "    v_" << g.first << " = " << startValue(g.second) << ";\n";
    writeBody(out, globalInit, false, "    ");
    out << "}\n\n";

    // 5. functions (main last)
    for (Function& f : functions) {
        bool isMain = (f.name == "main");
        defined.insert(f.name);
        localTypes.clear();

        if (isMain)
            out << "// ---- main program ----\nint main() {\n";
        else
            out << "// ---- function " << f.name << " ----\nValue f_" << f.name << "(" << paramList(f.params) << ") {\n";

        writeLocals(out, f.body, f.params, "    ");
        if (isMain)
            out << "    citu_init_globals();\n";
        writeBody(out, f.body, isMain, "    ");
        out << (isMain ? "    return 0;\n" : "    return Value();\n");
        out << "}\n\n";
    }
}

// ---------------- Writing the object symbol file ----------------
// The linker reads this to check every needed symbol is defined somewhere.

void writeSymbols(string fileName, string moduleName, string sourceName) {
    ofstream out(fileName);
    out << "MODULE " << moduleName << "\n";
    out << "SOURCE " << sourceName << "\n";
    for (const string& s : defined)
        out << "DEFINE " << s << "\n";
    for (const string& s : needed)
        out << "NEED " << s << "\n";
}

// ---------------- Main ----------------

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: exegen program.citu\n";
        return 1;
    }

    string fileName = argv[1];
    string baseName = fileName.substr(0, fileName.rfind('.'));

    // use the optimised code if it exists
    string tacName = baseName + "_opt.tac";
    if (!ifstream(tacName)) {
        tacName = baseName + ".tac";
        if (!ifstream(tacName)) {
            cout << "Cannot open " << baseName << "_opt.tac or " << baseName << ".tac (run codegen first)\n";
            return 1;
        }
    }

    readTac(tacName);

    // remember every declared name, so a variable called t1 is not taken for a temporary
    for (auto& g : globals) declaredNames.insert(g.first);
    for (ClassDef& c : classes) {
        for (auto& field : c.fields) declaredNames.insert(field.first);
        for (Function& m : c.methods) {
            for (string& p : m.params) declaredNames.insert(p);
            for (Instr& in : m.body) if (in.kind == "decl") declaredNames.insert(in.a);
        }
    }
    for (Function& f : functions) {
        for (string& p : f.params) declaredNames.insert(p);
        for (Instr& in : f.body) if (in.kind == "decl") declaredNames.insert(in.a);
    }

    string moduleName = baseName.substr(baseName.find_last_of("/\\") + 1);
    string targetName = baseName + "_gen.cpp";

    writeTarget(targetName, tacName);
    writeSymbols(baseName + ".lnk", moduleName, moduleName + "_gen.cpp");

    cout << "Read " << tacName << "\n";
    cout << "Target code written to " << targetName << "\n";
    cout << "Symbol file written to " << baseName << ".lnk ("
         << defined.size() << " defined, " << needed.size() << " needed)\n";
    return 0;
}
