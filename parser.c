#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// ========================================================================================================
// File Parser

char* fileParser(const char* fileName)
{
    FILE* file = NULL;
    long length = 0;
    char* buffer = NULL;

    file = fopen(fileName, "rb");
    if (!file)
    {
        perror("Error opening file");
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (length < 0)
    {
        fprintf(stderr, "Error: Could not determine file length\n");
        fclose(file);
        return NULL;
    }

    buffer = (char*)malloc((size_t)length + 1);
    if (!buffer)
    {
        fprintf(stderr, "Memory allocation failed\n");
        fclose(file);
        return NULL;
    }

    size_t read_bytes = fread(buffer, 1, (size_t)length, file);
    if (read_bytes != (size_t)length)
    {
        fprintf(stderr, "Error reading file, read %zu bytes instead of %ld\n", read_bytes, length);
        free(buffer);
        fclose(file);
        return NULL;
    }

    buffer[length] = '\0';
    fclose(file);
    return buffer; // free after use
}

// ========================================================================================================
// Lexer

typedef enum {
    TOK_INT,
    TOK_PRINT,
    TOK_ID,
    TOK_NUM,
    TOK_ASSIGN,   // =
    TOK_PLUS,     // +
    TOK_LPAREN,   // (
    TOK_RPAREN,   // )
    TOK_SEMI,     // ;
    TOK_EOF,
    TOK_INVALID
} TokenType;

typedef struct {
    TokenType type;
    char lexeme[64];  
    int line;
    int col;
} Token;

static char* lexerBuffer = NULL;
static int lexerIndex = 0;
static char currentChar = '\0';
static int lineNo = 1;
static int colNo = 0;

static void nextChar()
{
    if (!lexerBuffer)
    {
        currentChar = '\0';
        return;
    }

    currentChar = lexerBuffer[lexerIndex];

    if (currentChar == '\0')
        return;

    lexerIndex++;

    if (currentChar == '\n')
    {
        lineNo++;
        colNo = 0;
    }
    else
    {
        colNo++;
    }
}

static char peek()
{
    if (!lexerBuffer) return '\0';
    return lexerBuffer[lexerIndex];
}

static void lexerErrorAt(const char* msg, int line, int col)
{
    fprintf(stderr, "Lexer Error (%d:%d): %s\n", line, col, msg);
    exit(1);
}

static void skipWhiteSpace()
{
    while (currentChar != '\0' && isspace((unsigned char)currentChar))
    {
        nextChar();
    }
}

static void skipComment()
{
    // Comment style: ## comment until end of line
    if (currentChar == '#' && peek() == '#')
    {
        while (currentChar != '\0' && currentChar != '\n')
        {
            nextChar();
        }
    }
}

static Token makeToken(TokenType type, const char* lex, int line, int col)
{
    Token t;
    t.type = type;
    t.line = line;
    t.col = col;

    if (lex) strncpy(t.lexeme, lex, sizeof(t.lexeme) - 1);
    else t.lexeme[0] = '\0';

    t.lexeme[sizeof(t.lexeme) - 1] = '\0';
    return t;
}

static Token getToken()
{
    skipWhiteSpace();
    skipComment();
    skipWhiteSpace();

    int startLine = lineNo;
    int startCol = colNo;

    if (currentChar == '\0')
        return makeToken(TOK_EOF, "EOF", startLine, startCol);

    // Single-character tokens
    if (currentChar == '=')
    {
        nextChar();
        return makeToken(TOK_ASSIGN, "=", startLine, startCol);
    }
    if (currentChar == '+')
    {
        nextChar();
        return makeToken(TOK_PLUS, "+", startLine, startCol);
    }
    if (currentChar == '(')
    {
        nextChar();
        return makeToken(TOK_LPAREN, "(", startLine, startCol);
    }
    if (currentChar == ')')
    {
        nextChar();
        return makeToken(TOK_RPAREN, ")", startLine, startCol);
    }
    if (currentChar == ';')
    {
        nextChar();
        return makeToken(TOK_SEMI, ";", startLine, startCol);
    }

    // Number
    if (isdigit((unsigned char)currentChar))
    {
        char buf[64];
        int i = 0;

        while (isdigit((unsigned char)currentChar))
        {
            if (i < (int)sizeof(buf) - 1)
                buf[i++] = currentChar;
            nextChar();
        }
        buf[i] = '\0';

        return makeToken(TOK_NUM, buf, startLine, startCol);
    }

    // Identifier / keyword
    if (isalpha((unsigned char)currentChar) || currentChar == '_')
    {
        char buf[64];
        int i = 0;

        while (isalpha((unsigned char)currentChar) || isdigit((unsigned char)currentChar) || currentChar == '_')
        {
            if (i < (int)sizeof(buf) - 1)
                buf[i++] = currentChar;
            nextChar();
        }
        buf[i] = '\0';

        // Keywords
        if (strcmp(buf, "int") == 0)
            return makeToken(TOK_INT, buf, startLine, startCol);
        if (strcmp(buf, "print") == 0)
            return makeToken(TOK_PRINT, buf, startLine, startCol);

        return makeToken(TOK_ID, buf, startLine, startCol);
    }

    // Unknown character
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "Unexpected character '%c'", currentChar);
        lexerErrorAt(msg, startLine, startCol);
    }

    return makeToken(TOK_INVALID, "INVALID", startLine, startCol);
}

static void initLexer(char* source)
{
    lexerBuffer = source;
    lexerIndex = 0;
    lineNo = 1;
    colNo = 0;
    currentChar = '\0';
    nextChar(); // load first character
}

// ========================================================================================================
// Symbol Table (for semantic checks)

typedef struct {
    char name[64];
    int value;
    int isDeclared;
} Symbol;

static Symbol symbols[256];
static int symbolCount = 0;

static int findSymbol(const char* name)
{
    for (int i = 0; i < symbolCount; i++)
    {
        if (strcmp(symbols[i].name, name) == 0)
            return i;
    }
    return -1;
}

static int declareSymbol(const char* name)
{
    int idx = findSymbol(name);
    if (idx != -1)
        return idx; // already exists (we will treat redeclare as semantic error in parser)

    if (symbolCount >= 256)
    {
        fprintf(stderr, "Semantic Error: symbol table full\n");
        exit(1);
    }

    strncpy(symbols[symbolCount].name, name, sizeof(symbols[symbolCount].name) - 1);
    symbols[symbolCount].name[sizeof(symbols[symbolCount].name) - 1] = '\0';
    symbols[symbolCount].value = 0;
    symbols[symbolCount].isDeclared = 1;

    symbolCount++;
    return symbolCount - 1;
}

static void setSymbolValue(int idx, int value)
{
    symbols[idx].value = value;
}

static int getSymbolValue(int idx)
{
    return symbols[idx].value;
}

// ========================================================================================================
// Parser (Recursive Descent) + Executor

static Token currentToken;

static void parserError(const char* msg)
{
    fprintf(stderr, "Syntax Error (%d:%d): %s (got '%s')\n",
            currentToken.line, currentToken.col, msg, currentToken.lexeme);
    exit(1);
}

static void semanticError(const char* msg, const char* name)
{
    fprintf(stderr, "Semantic Error (%d:%d): %s '%s'\n",
            currentToken.line, currentToken.col, msg, name ? name : "");
    exit(1);
}

static void advance()
{
    currentToken = getToken();
}

static void expect(TokenType type, const char* what)
{
    if (currentToken.type != type)
        parserError(what);
    advance();
}

// Forward declarations (matching CFG non-terminals)
static void parseProgram();     // Program → StmtList EOF
static void parseStmtList();    // StmtList → Stmt StmtList 
static void parseStmt();        // Stmt → DeclStmt | PrintStmt
static void parseDeclStmt();    // DeclStmt → INT ID '=' Expr ';'
static void parsePrintStmt();   // PrintStmt → PRINT '(' Expr ')' ';'
static int  parseExpr();        // Expr → Factor ExprTail
static int  parseExprTail(int inherited);
static int  parseFactor();      // Factor → NUM | ID | '(' Expr ')'

// Program → StmtList EOF
static void parseProgram()
{
    parseStmtList();
    expect(TOK_EOF, "Expected end of file");
}

// StmtList → Stmt StmtList 
static void parseStmtList()
{
    while (currentToken.type == TOK_INT || currentToken.type == TOK_PRINT)
    {
        parseStmt();
    }
    // (do nothing)
}

// Stmt → DeclStmt | PrintStmt
static void parseStmt()
{
    if (currentToken.type == TOK_INT)
    {
        parseDeclStmt();
        return;
    }
    if (currentToken.type == TOK_PRINT)
    {
        parsePrintStmt();
        return;
    }

    parserError("Expected a statement (int / print)");
}

// DeclStmt → INT ID '=' Expr ';'
static void parseDeclStmt()
{
    expect(TOK_INT, "Expected 'int'");

    if (currentToken.type != TOK_ID)
        parserError("Expected identifier after 'int'");

    char varName[64];
    strncpy(varName, currentToken.lexeme, sizeof(varName) - 1);
    varName[sizeof(varName) - 1] = '\0';

    // Semantic: redeclare check
    if (findSymbol(varName) != -1)
        semanticError("Redeclaration of variable", varName);

    // Declare now
    int symIdx = declareSymbol(varName);

    advance(); // consume ID
    expect(TOK_ASSIGN, "Expected '=' after identifier");

    int value = parseExpr(); // evaluate expression

    expect(TOK_SEMI, "Expected ';' at end of declaration");

    setSymbolValue(symIdx, value);
}

// PrintStmt → PRINT '(' Expr ')' ';'
static void parsePrintStmt()
{
    expect(TOK_PRINT, "Expected 'print'");
    expect(TOK_LPAREN, "Expected '(' after 'print'");

    int value = parseExpr();

    expect(TOK_RPAREN, "Expected ')' after expression");
    expect(TOK_SEMI, "Expected ';' after print statement");

    printf("%d\n", value);
}

// Expr → Factor ExprTail
static int parseExpr()
{
    int left = parseFactor();
    return parseExprTail(left);
}

// ExprTail → '+' Factor ExprTail 
static int parseExprTail(int inherited)
{
    while (currentToken.type == TOK_PLUS)
    {
        advance(); // consume '+'
        int right = parseFactor();
        inherited = inherited + right;
    }
    return inherited; 
}

// Factor → NUM | ID | '(' Expr ')'
static int parseFactor()
{
    if (currentToken.type == TOK_NUM)
    {
        int value = atoi(currentToken.lexeme);
        advance();
        return value;
    }

    if (currentToken.type == TOK_ID)
    {
        int idx = findSymbol(currentToken.lexeme);
        if (idx == -1)
            semanticError("Use of undeclared variable", currentToken.lexeme);

        int value = getSymbolValue(idx);
        advance();
        return value;
    }

    if (currentToken.type == TOK_LPAREN)
    {
        advance(); // consume '('
        int value = parseExpr();
        expect(TOK_RPAREN, "Expected ')' to close '('");
        return value;
    }

    parserError("Expected NUM, ID, or '('");
    return 0; // unreachable
}

// ========================================================================================================
// main

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        printf("Error: Invalid number of arguments\n");
        printf("Argument needs to have the input file name\n");
        printf("Usage: ./parser inputfile\n");
        return 1;
    }

    char* fileContents = fileParser(argv[1]);
    if (!fileContents)
        return 1;

    // Init lexer + first token
    initLexer(fileContents);
    advance();

    // Parse + execute
    parseProgram();

    free(fileContents);
    return 0;
}
