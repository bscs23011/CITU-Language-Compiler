# CITU Compiler

A compiler for **Citu**, a C++-like programming language whose keywords are Roman Urdu words (`agar` = if, `jab tak` = while, `kholo` / `bnd kro` = `{` / `}`).

The compiler is written in C++ and built in phases. Each phase is a **separate program** that reads the file written by the phase before it and writes a new file for the phase after it:

```
program.citu
    │
    ▼
 [ lexer ]      Phase 2 ──►  program.tok      (token list)
    │
    ▼
 [ parser ]     Phase 2 ──►  program.ast      (abstract syntax tree)
    │
    ▼
 [ semantic ]   Phase 3 ──►  program.sym      (symbol table)
    │
    ▼
 [ codegen ]    Phase 4 ──►  program.tac      (three-address code)
    │
    ▼
 [ optimizer ]  Phase 4 ──►  program_opt.tac  (optimised three-address code)

Every phase writes its errors to program.err.
A phase refuses to run if an earlier phase reported errors.
```

---

## Contents

1. [The Citu language](#1-the-citu-language)
2. [Phase 1: language design](#2-phase-1-language-design)
3. [Phase 2: lexer](#3-phase-2-lexer-lexercpp)
4. [Phase 2: parser](#4-phase-2-parser-parsercpp)
5. [Phase 3: semantic analyzer](#5-phase-3-semantic-analyzer-semanticcpp)
6. [Phase 4 Part 1: code generator](#6-phase-4-part-1-code-generator-codegencpp)
7. [Phase 4 Part 2: optimizer](#7-phase-4-part-2-optimizer-optimizercpp)
8. [Summary of all files](#8-summary-of-all-files)

---

## 1. The Citu language

### Keywords

| Category | Citu = C++ |
|---|---|
| Structure | `shuru` = main, `khatam` = end program, `kholo` = `{`, `bnd kro` = `}` |
| Selection | `agar` = if, `warna` = else, `chuno` = switch, `soorat` = case, `baqi` = default |
| Loops | `jab tak` = while, `har` = for, `karo` = do |
| Jumps | `ruko` = break, `aagay` = continue, `wapis` = return |
| Types | `adad` = int, `ashariya` = float, `harf` = char, `lafz` = string, `sachai` = bool, `khali` = void |
| Values / modifier | `sach` = true, `jhoot` = false, `pakka` = const |
| Functions, classes | `kaam` = function, `jamaat` = class |
| Input / output | `likho` = print (cout), `parho` = input (cin) |
| Logic | `aur` = `&&`, `ya` = `\|\|`, `nahi` = `!` |

- `bnd kro` and `jab tak` are written as two words but are **one token** each.
- `warna agar` (else-if) is not a keyword: it is `warna` followed by a new `agar`, as in C++.
- Operators (`+ - * / % ++ -- = == != < > <= >= .`) and punctuation (`; , ( ) :`) are the same as C++.

### Example program

```
shuru kholo
    adad marks;
    likho("Enter marks: ");
    parho(marks);

    agar (marks < 0 ya marks > 100) kholo
        likho("Invalid marks\n");
    bnd kro warna agar (marks >= 50) kholo
        likho("Pass\n");
    bnd kro warna kholo
        likho("Fail\n");
    bnd kro
    khatam;
bnd kro
```

This Grade Checker program (`test_correct.citu`) is used for every example in this README.

---

## 2. Phase 1: language design

Phase 1 was the design document (in the `doc` folder). It defined:

1. **Three example programs** showing the language features.
2. **The grammar:** the token list (lexical rules) and a context-free grammar (syntax rules).
3. **The data structures** of the compiler: token list, symbol table, AST, three-address code, error list.
4. **The intermediate file formats** each phase writes (described in the sections below).

---

## 3. Phase 2: lexer (`lexer.cpp`)

**Job:** read the source code character by character and group the characters into **tokens**.

### Input: `program.citu`

Plain-text Citu source code (see the example in Section 1).

### Architecture

A **hand-written scanner** (a hand-coded finite automaton), built around one main loop.

- The whole file is read into one string; an index `pos` points at the current character.
- `peek()` looks ahead without moving; `advance()` moves forward and counts lines at every `\n`.
- The main loop `tokenize()` skips spaces and comments, then **decides by the first character**:

| First character | Function | Produces |
|---|---|---|
| letter or `_` | `lexWord()` | a keyword (checked with `getKeyword()`) or `ID` |
| digit | `lexNumber()` | `INT_LIT` or `FLOAT_LIT` |
| `'` | `lexChar()` | `CHAR_LIT` |
| `"` | `lexString()` | `STRING_LIT` |
| a symbol | `lexSymbol()` | an operator or punctuation token |
| anything else | | an "invalid character" error |

- **Longest match:** two-character operators (`>=`, `==`, `++`) are checked before one-character ones, and a whole word is read before it is compared with the keywords (so `harfs` is an `ID`, not `harf` + `s`).
- **Two-word keywords:** when the word `bnd` is read, the next word must be `kro`; together they give one `BND_KRO` token. `jab` + `tak` works the same way.
- **Error handling:** an error is recorded and the lexer **continues**, so all lexical errors are reported in one run.
- An `EOF` token is added at the end.

**Data structure:**

```cpp
struct Token { string type; string lexeme; int line; };
vector<Token> tokenList;
vector<string> errorList;
```

### Output: `program.tok`

One token per line: **line number, token type, lexeme**.

```
1   SHURU        shuru
1   KHOLO        kholo
2   ADAD         adad
2   ID           marks
2   SEMICOLON    ;
3   LIKHO        likho
3   LPAREN       (
3   STRING_LIT   "Enter marks: "
3   RPAREN       )
3   SEMICOLON    ;
...
14  BND_KRO      bnd kro
15  EOF
```

The Grade Checker gives **58 tokens**.

### Errors it detects

| Input | Message |
|---|---|
| `@`, `$`, `#` | invalid character '@' |
| `2.` | bad number '2.' (digit expected after '.') |
| `"hi` | unclosed string literal |
| `''` | empty character literal |
| `bnd` without `kro` | 'bnd' must be followed by 'kro' |
| `/* ...` with no end | unclosed comment |

Error file format: `[LEXER] line 2: invalid character '@'`

---

## 4. Phase 2: parser (`parser.cpp`)

**Job:** check that the tokens follow the grammar, and build the **Abstract Syntax Tree (AST)**.

### Input: `program.tok`

The token file from the lexer. Each line is read as `line`, `type`, and the **rest of the line** as the lexeme, so lexemes with spaces (`"Enter marks: "`, `bnd kro`) survive. The parser refuses to run if `program.err` contains lexer errors.

### Architecture

A **hand-written recursive-descent parser** (top-down, predictive):

- **One function per grammar rule.** `IfStmt → agar ( Expr ) Block ElsePart` becomes `parseIf()`. The rule is written as a comment above each function.
- **`expect(type)`** is the core helper: the next token must be of that type, otherwise a syntax error is reported (`expected ')' but found 'kholo'`).
- **LL(1)**: one token of lookahead decides which rule to use. The only exception is a statement starting with an identifier: `ID ID` (e.g. `Rectangle r;`) is a declaration, otherwise an expression, so that one point looks at **two** tokens.
- **Left recursion removed:** `AddExpr → AddExpr + Term` would recurse forever, so it is written as a `while` loop (`Term { + Term }`). The loop still builds a left-associative tree.
- **Precedence** comes from the chain of expression functions:
  `parseExpression (=)` → `parseOr (ya)` → `parseAnd (aur)` → `parseEquality (== !=)` → `parseRelational (< > <= >=)` → `parseAdditive (+ -)` → `parseTerm (* / %)` → `parseUnary` → `parsePostfix` → `parsePrimary`.
- **Error handling:** stops at the **first** syntax error. A missing `;` is reported on the line where it belongs (the line of the previous token).

**Data structure:**

```cpp
struct Node { string type; string value; int line; vector<Node*> children; };
```

### Output: `program.ast`

One tree node per line. **Two spaces of indentation = one level deeper.** Each line is `NodeType value  (line N)`. Punctuation (`;`, `( )`, `kholo`, `bnd kro`) is checked and then left out, which is what makes it an *abstract* syntax tree.

```
Program  (line 1)
  MainBlock  (line 1)
    VarDecl adad marks  (line 2)
    Print  (line 3)
      StringLit "Enter marks: "  (line 3)
    Input  (line 4)
      Id marks  (line 4)
    If  (line 6)
      BinaryOp ya  (line 6)
        BinaryOp <  (line 6)
          Id marks  (line 6)
          IntLit 0  (line 6)
        BinaryOp >  (line 6)
          Id marks  (line 6)
          IntLit 100  (line 6)
      Block  (line 6)
        Print  (line 7)
          StringLit "Invalid marks\n"  (line 7)
      Else  (line 8)
        If  (line 8)
          BinaryOp >=  (line 8)
            Id marks  (line 8)
            IntLit 50  (line 8)
          Block  (line 8)
            Print  (line 9)
              StringLit "Pass\n"  (line 9)
          Else  (line 10)
            Block  (line 10)
              Print  (line 11)
                StringLit "Fail\n"  (line 11)
    Exit  (line 13)
```

### Node types

| Node | Value | Children |
|---|---|---|
| `Program` | | constants, functions, classes, `MainBlock` |
| `VarDecl` / `ConstDecl` | `type name` | optional starting value |
| `Function` | `returnType name` | `Params` (`Param type name` …), `Block` |
| `Class` | class name | `VarDecl` fields, `Function` methods |
| `If` | | condition, `Block`, optional `Else` |
| `While` / `DoWhile` | | condition and `Block` |
| `For` | | start, condition, update (`Empty` if missing), `Block` |
| `Switch` | | value, `Case 'a'` …, `Default` |
| `Print` / `Input` / `Return` | | the values |
| `Break` / `Continue` / `Exit` | | |
| `Assign`, `BinaryOp`, `UnaryOp`, `PostfixOp` | operator | operands |
| `Call` / `MethodCall` / `Member` | name | (object and) arguments |
| `Id`, `IntLit`, `FloatLit`, `CharLit`, `StringLit`, `BoolLit` | the name or value | |

Error file format: `[PARSER] line 2: missing ';' after 'marks'`

---

## 5. Phase 3: semantic analyzer (`semantic.cpp`)

**Job:** check that the program **makes sense** (types, declarations, scopes) and build the **symbol table**.

### Input: `program.ast`

The AST file from the parser (format in Section 4). `readAst()` rebuilds the tree from the indentation and reads the line number from the `(line N)` at the end of each line.

### Architecture

A **tree walk** over the AST with a **scoped symbol table**:

- **Symbol table = a stack of scopes:** `vector< map<string, Symbol> >`. Each `kholo` pushes a new map, each `bnd kro` pops it. Scope 0 is global (constants, functions, classes).
- **`declare()`** checks only the current scope (a second `adad x` in the same block is an error; reusing a name in an inner block is allowed, as in C++).
- **`lookup()`** searches from the innermost scope outwards.
- **`typeOf(node)`** works out the type of every expression. When something is wrong it returns `"error"`, which every check accepts, so **one mistake gives one message** and the analyzer can report **all** errors in one run.
- **Context counters:** `loopDepth` and `switchDepth` (for `ruko` / `aagay`), `currentReturnType` (for `wapis`).
- A function is declared **before** its body is checked, so recursion works.
- Classes are checked in two steps: first all fields and method headers are collected, then the method bodies are checked with the fields visible.

**Data structure:**

```cpp
struct Symbol {
    string name;
    string kind;            // variable, constant, parameter, function, class, field, method
    string type;            // adad, ashariya, harf, lafz, sachai, khali or a class name
    int scope;              // 0 = global, 1 = first block, ...
    int line;
    vector<string> params;  // functions and methods: parameter types
};
```

### Rules it checks

1. Every name is declared before it is used.
2. No name is declared twice in the same scope.
3. A `pakka` constant cannot be changed.
4. Conditions of `agar`, `jab tak`, `har` and `karo` are `sachai`.
5. Operators get the right types (`+ - * /` on numbers, `+` also joins two `lafz`, `%` on `adad`, `aur ya nahi` on `sachai`).
6. Assignments have compatible types (`adad` may go into `ashariya`, not the reverse).
7. Function calls have the right number and types of arguments.
8. `wapis` matches the function's return type; a `khali` function returns no value; a non-`khali` function must return a value.
9. `ruko` only inside a loop or `chuno`; `aagay` only inside a loop.
10. `chuno` uses an `adad` or `harf`; `soorat` values have that type and are not repeated.
11. `.` is only used on class objects, and the member exists.

### Output: `program.sym`

One symbol per line: **name, kind, type, scope, line, parameter types**. For the Grade Checker:

```
NAME          KIND       TYPE       SCOPE  LINE  PARAMS
marks         variable   adad       1      2     -
```

For a program with functions:

```
NAME          KIND       TYPE       SCOPE  LINE  PARAMS
greet         function   khali      0      1     lafz
name          parameter  lafz       1      1     -
add           function   adad       0      5     adad, adad
a             parameter  adad       1      5     -
b             parameter  adad       1      5     -
isEven        function   sachai     0      9     adad
n             parameter  adad       1      9     -
result        variable   adad       1      15    -
```

### Example errors

```
[SEMANTIC] line 21: 'x' is already declared in this scope (on line 20)
[SEMANTIC] line 22: 'y' is not declared
[SEMANTIC] line 23: cannot assign lafz to adad 'z'
[SEMANTIC] line 24: 'MAX' is a constant (pakka) and cannot be changed
[SEMANTIC] line 25: condition of 'agar' must be sachai, found adad
[SEMANTIC] line 29: 'add' needs 2 argument(s) but 1 given
[SEMANTIC] line 33: 'ruko' can only be used inside a loop or chuno
```

---

## 6. Phase 4 Part 1: code generator (`codegen.cpp`)

**Job:** translate the AST into simple, unoptimised **three-address code (TAC)**.

### Input: `program.ast`

The same AST file the semantic analyzer read (Section 4). The code generator refuses to run if `program.err` contains any error, so it only translates programs that passed every check.

### Architecture

A **syntax-directed translation**: a recursive walk over the AST in which every node type has a fixed translation.

- **`genExpr(node)`** writes the instructions for an expression and returns the **place** that holds its result: a variable, a literal, or a new temporary (`newTemp()` gives `t1, t2, …`).
  `a + b * c` becomes `t1 = b * c`, `t2 = a + t1`, and returns `t2`.
- **`genStatement(node)`** translates each statement with a fixed pattern of labels (`newLabel()` gives `L1, L2, …`) and jumps.
- Two stacks, **`breakLabels`** and **`continueLabels`**, hold the current loop's end and next labels, so `ruko` and `aagay` become a plain `GOTO`.
- It is deliberately simple: it never looks back at what it produced. Cleaning up is the optimizer's job.

| Citu | TAC pattern |
|---|---|
| `agar (c) {A} warna {B}` | `IFFALSE t GOTO Lelse` · A · `GOTO Lend` · `LABEL Lelse` · B · `LABEL Lend` |
| `jab tak (c) {body}` | `LABEL Lstart` · test · `IFFALSE t GOTO Lend` · body · `GOTO Lstart` · `LABEL Lend` |
| `har (s; c; u) {body}` | s · `LABEL Lstart` · test · body · `LABEL Lnext` · u · `GOTO Lstart` · `LABEL Lend` |
| `karo {body} jab tak (c);` | `LABEL Lstart` · body · `LABEL Lnext` · test · `IFFALSE t GOTO Lend` · `GOTO Lstart` · `LABEL Lend` |
| `chuno` | all tests first, then the case bodies in order (a case without `ruko` falls through) |
| `x++` | `t = x` · `x = x + 1` (the value is the old `x`) |
| `add(4, 6)` | `PARAM 4` · `PARAM 6` · `t = CALL add, 2` |

### Output: `program.tac`

One instruction per line.

| Instruction | Meaning |
|---|---|
| `x = y op z` | arithmetic, comparison or logic (`+ - * / % < > <= >= == != aur ya`) |
| `x = op y` | `nahi y` or `- y` |
| `x = y` | copy |
| `DECL x type` | declare a variable |
| `READ x` / `PRINT x` | input / output (one `PRINT` per value) |
| `LABEL L` / `GOTO L` | jump target / jump |
| `IFFALSE x GOTO L` | jump to `L` if `x` is false |
| `PARAM x` / `t = CALL f, n` | pass an argument / call `f` with `n` arguments |
| `RETURN x` | return from a function |
| `FUNC f(a, b)` … `ENDFUNC f` | a function (`main` is the `shuru` block) |
| `CLASS C` … `ENDCLASS C` | a class, its methods as `FUNC C.method()` |
| `EXIT` | end of program (`khatam`) |

The Grade Checker gives **21 instructions**:

```
FUNC main()
DECL marks adad
PRINT "Enter marks: "
READ marks
t1 = marks < 0
t2 = marks > 100
t3 = t1 ya t2
IFFALSE t3 GOTO L1
PRINT "Invalid marks\n"
GOTO L2
LABEL L1
t4 = marks >= 50
IFFALSE t4 GOTO L3
PRINT "Pass\n"
GOTO L4
LABEL L3
PRINT "Fail\n"
LABEL L4
LABEL L2
EXIT
ENDFUNC main
```

---

## 7. Phase 4 Part 2: optimizer (`optimizer.cpp`)

**Job:** make the three-address code smaller and faster **without changing what the program does**.

### Input: `program.tac`

The TAC file from the code generator (format in Section 6).

### Architecture

A set of **independent optimisation passes** over a list of instructions:

- Each line is split into its parts:
  ```cpp
  struct Instr { string kind, dest, a, op, b, text; };
  ```
- Each optimisation is **one function that scans the code once**. The 11 passes run in a loop **until nothing changes**, because one pass often makes another possible.
- **Safety rule:** only **temporaries** are ever replaced by their values, never user variables. A temporary is assigned exactly once, so replacing it is always safe; a variable can change between two lines. Every name from the `DECL` and `FUNC` lines is remembered, so a user variable called `t1` is never mistaken for a temporary.

| Pass | Before | After |
|---|---|---|
| Constant folding | `t1 = 3 * 4` | `t1 = 12` |
| Constant propagation | `t1 = 12` · `t2 = 2 + t1` | `t2 = 2 + 12` |
| Algebraic simplification | `t4 = area * 1` | `t4 = area` |
| Extra copy removal | `t2 = sum + i` · `sum = t2` | `sum = sum + i` |
| Dead code elimination | `t3 = i` (never used) | removed |
| Constant conditions | `IFFALSE sach GOTO L2` | removed |
| Condition inversion | `t1 = x == 'a'` · `IFFALSE t1 GOTO L9` · `GOTO L5` · `LABEL L9` | `t1 = x != 'a'` · `IFFALSE t1 GOTO L5` |
| Unreachable code | instructions after `GOTO` / `RETURN` / `EXIT` before the next label | removed |
| Jump to next line | `GOTO L4` · `LABEL L4` | `GOTO` removed |
| Jump to a jump | `GOTO L1`, where `L1` is `GOTO L7` | `GOTO L7` |
| Merge / remove labels | `LABEL L4` · `LABEL L2` | one label; every `GOTO L2` becomes `GOTO L4` |

### Output: `program_opt.tac`

Same format as `program.tac`. For the Grade Checker the two back-to-back labels are merged (21 → 20 instructions):

```
...
PRINT "Invalid marks\n"
GOTO L4
...
LABEL L3
PRINT "Fail\n"
LABEL L4
EXIT
ENDFUNC main
```

The optimizer also prints a summary of which passes it used. For the optimizer test program:

```
Instructions: 40 -> 22 (18 removed)
  Algebraic simplification    2
  Constant condition          2
  Constant folding            4
  Constant propagation        3
  Dead code removed           1
  Extra copy removed          3
  Jump to jump shortened      1
  Jump to next line removed   2
  Labels merged               2
  Unreachable code removed    2
  Unused label removed        3
```

### Results

| Program | Before | After |
|---|---|---|
| Grade Checker | 21 | 20 |
| Loops | 32 | 28 |
| Menu (switch) | 43 | 34 |
| Guessing game | 50 | 44 |
| Optimizer test program | 40 | 22 |

Every optimised program was run against the original with the same inputs, and the outputs were identical.

---

## 8. Summary of all files

| Phase | Program | Input | Output | Architecture |
|---|---|---|---|---|
| 1 | (design document) | | `doc/` | language design, tokens, CFG, data structures, file formats |
| 2 | `lexer.cpp` | `.citu` source | `.tok` token list | hand-written scanner (finite automaton), longest match |
| 2 | `parser.cpp` | `.tok` | `.ast` syntax tree | recursive descent, LL(1) (LL(2) at one point) |
| 3 | `semantic.cpp` | `.ast` | `.sym` symbol table | tree walk with a stack of scopes, type checking |
| 4.1 | `codegen.cpp` | `.ast` | `.tac` three-address code | syntax-directed translation |
| 4.2 | `optimizer.cpp` | `.tac` | `_opt.tac` | repeated optimisation passes |
| all | | | `.err` | `[PHASE] line N: message`, empty if no errors |
