// Citu Linker
// Joins the program with the Citu runtime library into one executable.
//
// Step 1  read the object symbol file (.lnk) of every module
// Step 2  build the global symbol table and check it:
//           - every symbol is defined only once
//           - every symbol a module NEEDS is DEFINED by some module
//           - there is exactly one entry point, main
// Step 3  write the link map (.map)
// Step 4  compile every module into an object file (.o) and link them into program.exe
//
// Usage:   linker program.citu
// Input:   program.lnk, program_gen.cpp      (made by exegen)
//          citu_runtime.lnk, citu_runtime.cpp, citu_runtime.h   (the runtime library)
// Output:  program.map   (link map)
//          program.exe   (the executable)
//          program.err   (link errors, if any)

#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>
#include <map>
#include <cstdlib>
using namespace std;

// ---------------- Data structures ----------------

// One module = one object symbol file (.lnk)
struct Module {
    string name;              // e.g. test_correct, citu_runtime
    string folder;            // folder of the .lnk file
    string source;            // its source file, e.g. test_correct_gen.cpp
    string object;            // its object file, e.g. test_correct.o
    vector<string> defines;   // symbols it provides
    vector<string> needs;     // symbols it uses
};

vector<Module> modules;
map<string, string> symbolTable;          // symbol -> module that defines it
map<string, vector<string>> usedBy;       // symbol -> modules that need it
vector<string> errors;

void linkError(string message) {
    errors.push_back("[LINKER] " + message);
}

// ---------------- Step 1: read the modules ----------------

string folderOf(string path) {
    size_t slash = path.find_last_of("/\\");
    if (slash == string::npos)
        return "";
    return path.substr(0, slash + 1);
}

bool fileExists(string path) {
    return ifstream(path).good();
}

bool readModule(string path) {
    ifstream file(path);
    if (!file)
        return false;

    Module m;
    m.folder = folderOf(path);
    string word, value;
    while (file >> word >> value) {
        if (word == "MODULE")      m.name = value;
        else if (word == "SOURCE") m.source = value;
        else if (word == "DEFINE") m.defines.push_back(value);
        else if (word == "NEED")   m.needs.push_back(value);
    }
    m.object = m.name + ".o";
    modules.push_back(m);
    return true;
}

// ---------------- Step 2: build and check the symbol table ----------------

void resolveSymbols() {
    // every symbol must be defined only once
    for (Module& m : modules) {
        for (string& s : m.defines) {
            if (symbolTable.count(s))
                linkError("'" + s + "' is defined in both " + symbolTable[s] + " and " + m.name);
            else
                symbolTable[s] = m.name;
        }
    }

    // there must be an entry point
    if (!symbolTable.count("main"))
        linkError("no entry point: 'main' (shuru) is not defined");

    // every needed symbol must be defined somewhere
    for (Module& m : modules) {
        for (string& s : m.needs) {
            usedBy[s].push_back(m.name);
            if (!symbolTable.count(s))
                linkError("undefined reference to '" + s + "' (needed by " + m.name + ")");
        }
    }
}

// ---------------- Step 3: write the link map ----------------

void writeMap(string fileName, string exeName) {
    ofstream out(fileName);
    out << "LINK MAP for " << exeName << "\n\n";

    out << "MODULES\n";
    for (Module& m : modules)
        out << "  " << left << setw(16) << m.name << setw(22) << m.source << "-> " << m.object << "\n";

    out << "\nSYMBOLS\n";
    out << "  " << left << setw(18) << "NAME" << setw(16) << "DEFINED IN" << "USED BY\n";
    for (auto& entry : symbolTable) {
        string users = "-";
        if (usedBy.count(entry.first)) {
            users = "";
            for (string& u : usedBy[entry.first]) {
                if (users != "") users += ", ";
                users += u;
            }
        }
        out << "  " << left << setw(18) << entry.first << setw(16) << entry.second << users << "\n";
    }

    out << "\nENTRY POINT  main\n";
}

// ---------------- Step 4: compile and link ----------------

// Run a command; returns true if it worked
bool run(string command) {
    cout << "  " << command << "\n";
    return system(command.c_str()) == 0;
}

string quote(string path) {
    return "\"" + path + "\"";
}

bool build(string exeName, string outFolder) {
    string objects = "";

    // compile each module into an object file
    for (Module& m : modules) {
        string source = m.folder + m.source;
        string object = outFolder + m.object;
        string includeFolder = (m.folder == "") ? "." : m.folder.substr(0, m.folder.size() - 1);   // no trailing \ (Windows)

        string includes = "-I" + quote(includeFolder);
        if (includeFolder != ".")
            includes += " -I.";                   // the runtime header may be in the current folder

        if (!run("g++ -std=c++17 " + includes + " -c " + quote(source) + " -o " + quote(object))) {
            linkError("compiling " + m.source + " failed (is g++ installed?)");
            return false;
        }
        objects += " " + quote(object);
    }

    // link the object files into one executable
    if (!run("g++" + objects + " -o " + quote(exeName))) {
        linkError("linking the object files failed");
        return false;
    }
    return true;
}

// ---------------- Main ----------------

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: linker program.citu\n";
        return 1;
    }

    string fileName = argv[1];
    string baseName = fileName.substr(0, fileName.rfind('.'));
    string folder = folderOf(baseName);
    string exeName = baseName + ".exe";

    // Step 1: the program module and the runtime library module
    if (!readModule(baseName + ".lnk")) {
        cout << "Cannot open " << baseName << ".lnk (run exegen first)\n";
        return 1;
    }
    string runtime = folder + "citu_runtime.lnk";
    if (!fileExists(runtime))
        runtime = "citu_runtime.lnk";
    if (!readModule(runtime)) {
        cout << "Cannot find citu_runtime.lnk (copy the runtime library into this folder)\n";
        return 1;
    }

    cout << "Linking " << modules.size() << " modules:";
    for (Module& m : modules)
        cout << " " << m.name;
    cout << "\n";

    // Step 2 and 3
    resolveSymbols();
    writeMap(baseName + ".map", exeName);
    cout << symbolTable.size() << " symbols resolved, link map written to " << baseName << ".map\n";

    // Step 4 (only if the symbols are all right)
    if (errors.empty()) {
        cout << "Building:\n";
        build(exeName, folder);
    }

    ofstream err(baseName + ".err");
    for (string& e : errors)
        err << e << "\n";

    if (!errors.empty()) {
        cout << errors.size() << " link error(s) written to " << baseName << ".err:\n";
        for (string& e : errors)
            cout << "  " << e << "\n";
        return 1;
    }

    cout << "Executable written to " << exeName << "\n";
    return 0;
}
