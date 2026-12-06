/* ==================================================================
 *  INFIX -> POSTFIX / PREFIX CONVERTER  (menu-driven, v3)
 * ------------------------------------------------------------------
 *  Operators : + - * / % ^      Brackets : () {} []
 *  Features
 *   1. Tokenizer  - multi-character alphanumeric operands (x1, 25, total)
 *   2. Validator  - bracket nesting/type/order + operator syntax,
 *                   caret (^) under the exact error position
 *   3. Unary minus / plus support  (-a, +b, 2^-3, -(a+b))
 *   4. Infix -> Postfix with a step-by-step CONVERSION TABLE
 *   5. Prefix expression (taken from the expression tree)
 *   6. Postfix EVALUATION with a live value-stack table
 *   7. Expression tree + Preorder / Inorder / Postorder + tree drawing
 *   8. Session summary (converted / rejected counts)
 *
 *  In postfix / prefix output, '~' means unary minus.
 *  Compile : gcc infix_converter.c -o infix_converter -lm
 * ================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>

#define MAX  200
#define TLEN 32

/* set to 0 if your terminal shows strange characters like [1;31m */
#define USE_COLOR 1
#if USE_COLOR
  #define RED "\033[1;31m"
  #define GRN "\033[1;32m"
  #define YEL "\033[1;33m"
  #define CYN "\033[1;36m"
  #define MAG "\033[1;35m"
  #define DIM "\033[2m"
  #define RST "\033[0m"
#else
  #define RED ""
  #define GRN ""
  #define YEL ""
  #define CYN ""
  #define MAG ""
  #define DIM ""
  #define RST ""
#endif

#define NEG '~'          /* internal symbol for unary minus */

typedef enum { OPERAND, OPERATOR, UNARY, OPEN, CLOSE } Type;

/* ---------- global state ---------- */
char  src[MAX * 2];            /* original expression text            */
char  tokens[MAX][TLEN];       /* tokenized infix expression          */
Type  ttype[MAX];              /* type of each token                  */
int   tpos[MAX];               /* column of each token in src         */
int   ntok = 0;

char  post[MAX][TLEN];         /* last valid postfix result           */
int   npost = 0;
int   haveExpr = 0;            /* 1 once a valid expression is stored */
int   okCount = 0, badCount = 0;

/* ---------- character stack ---------- */
char stk[MAX];
int  spos[MAX];                /* source position of each stacked bracket */
int  top = -1;

void push(char c)          { stk[++top] = c; }
void pushp(char c, int p)  { stk[++top] = c; spos[top] = p; }
char pop(void)             { return stk[top--]; }
char peek(void)            { return stk[top]; }
int  isEmpty(void)         { return top == -1; }

/* ---------- helpers ---------- */
int isOpen(char c)  { return c == '(' || c == '{' || c == '['; }
int isClose(char c) { return c == ')' || c == '}' || c == ']'; }
int isOper(char c)  { return c != '\0' && strchr("+-*/%^", c) != NULL; }
int isStackOp(char c) { return isOper(c) || c == NEG; }

int matches(char o, char c) {
    return (o == '(' && c == ')') || (o == '{' && c == '}') || (o == '[' && c == ']');
}
char closerOf(char c) { return c == '(' ? ')' : c == '{' ? '}' : ']'; }
char openerOf(char c) { return c == ')' ? '(' : c == '}' ? '{' : '['; }

/* + - (1) < * / % (2) < unary minus (3) < ^ (4) */
int prec(char c) {
    return c == '^' ? 4 : c == NEG ? 3 :
           (c == '*' || c == '/' || c == '%') ? 2 : 1;
}
int rightAssoc(char c) { return c == '^' || c == NEG; }

int allDigits(const char *s) {
    for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

int readLine(char *buf, int size) {
    if (!fgets(buf, size, stdin)) return 0;
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

/* print an error message and a caret under the offending position */
void errAt(int pos, const char *fmt, ...) {
    va_list ap;
    printf("\n  " RED "X INVALID: ");
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf(RST "\n    " YEL "%s" RST "\n    %*s" RED "^" RST "\n", src, pos, "");
}

/* ---------- tokenizer ---------- */
int tokenize(void) {
    int i = 0, n = (int)strlen(src);
    ntok = 0;
    while (i < n) {
        if (isspace((unsigned char)src[i])) { i++; continue; }
        if (ntok >= MAX - 1) { errAt(i, "expression too long."); return 0; }
        tpos[ntok] = i;
        if (isalnum((unsigned char)src[i])) {
            int k = 0;
            while (i < n && isalnum((unsigned char)src[i])) {
                if (k < TLEN - 1) tokens[ntok][k++] = src[i];
                i++;
            }
            tokens[ntok][k] = '\0';
            ttype[ntok++] = OPERAND;
        } else if (isOper(src[i]) || isOpen(src[i]) || isClose(src[i])) {
            tokens[ntok][0] = src[i];
            tokens[ntok][1] = '\0';
            ttype[ntok] = isOper(src[i]) ? OPERATOR : isOpen(src[i]) ? OPEN : CLOSE;
            ntok++; i++;
        } else {
            errAt(i, "illegal character '%c'.", src[i]);
            return 0;
        }
    }
    if (ntok == 0) { errAt(0, "empty expression."); return 0; }
    return 1;
}

/* ---------- validation (also detects unary + / -) ---------- */
int validate(void) {
    int wantOperand = 1, i;
    top = -1;

    for (i = 0; i < ntok; i++) {
        char c = tokens[i][0];
        int  p = tpos[i];

        switch (ttype[i]) {
        case OPERAND:
            if (!wantOperand) { errAt(p, "missing operator before operand '%s'.", tokens[i]); return 0; }
            wantOperand = 0;
            break;
        case OPEN:
            if (!wantOperand) { errAt(p, "missing operator before '%c'.", c); return 0; }
            pushp(c, p);
            wantOperand = 1;
            break;
        case OPERATOR:
            if (wantOperand) {
                if (c == '-' || c == '+') { ttype[i] = UNARY; break; }   /* sign, not binary */
                errAt(p, "operator '%c' has no valid left operand.", c);
                return 0;
            }
            wantOperand = 1;
            break;
        case CLOSE:
            if (wantOperand) {
                errAt(p, (i && ttype[i-1] == OPEN) ? "empty brackets - nothing inside."
                                                    : "operator is missing its right operand.");
                return 0;
            }
            if (isEmpty())            { errAt(p, "'%c' has no matching '%c'.", c, openerOf(c)); return 0; }
            if (!matches(pop(), c))   { errAt(p, "bracket type mismatch at '%c'.", c); return 0; }
            wantOperand = 0;
            break;
        default: break;
        }
    }
    if (wantOperand) { errAt((int)strlen(src), "expression ends with an operator."); return 0; }
    if (!isEmpty())  { errAt(spos[top], "bracket '%c' is never closed.", peek()); return 0; }
    return 1;
}

/* ---------- infix -> postfix with trace table ---------- */
static void joinTokens(char *dst, char t[][TLEN], int n) {
    int i; dst[0] = '\0';
    for (i = 0; i < n; i++) { strcat(dst, t[i]); if (i < n - 1) strcat(dst, " "); }
}

static void stackStr(char *dst) {
    int i, k = 0;
    for (i = 0; i <= top; i++) { dst[k++] = stk[i]; if (i < top) dst[k++] = ' '; }
    dst[k] = '\0';
}

static void row(int step, const char *tok, const char *act, char out[][TLEN], int n) {
    char s[MAX * 2], o[MAX * TLEN];
    stackStr(s);
    joinTokens(o, out, n);
    printf("| %-4d | " YEL "%-8s" RST " | " MAG "%-18s" RST " | %-26s | %s\n", step, tok, s, o, act);
}

static void popOut(char out[][TLEN], int *n, char *act) {
    char c = pop();
    char b[8];
    out[*n][0] = c; out[*n][1] = '\0'; (*n)++;
    sprintf(b, " '%c'", c);
    strcat(act, b);
}

#define LINE "+------+----------+--------------------+----------------------------+-----------------------------\n"

void toPostfix(char out[][TLEN], int *n, int trace) {
    int i, step = 1;
    char act[200];
    top = -1; *n = 0;

    if (trace) {
        printf("\n  " CYN "INFIX -> POSTFIX CONVERSION TABLE" RST "\n");
        printf(LINE);
        printf("| Step | Token    | Stack              | Postfix output             | Action\n");
        printf(LINE);
    }

    for (i = 0; i < ntok; i++) {
        char c = tokens[i][0];
        act[0] = '\0';

        if (ttype[i] == OPERAND) {
            strcpy(out[(*n)++], tokens[i]);
            strcpy(act, "Operand -> add to output");
        } else if (ttype[i] == OPEN) {
            push(c);
            sprintf(act, "Open bracket -> push '%c'", c);
        } else if (ttype[i] == CLOSE) {
            strcpy(act, "Close bracket -> pop to output:");
            while (!isEmpty() && !isOpen(peek())) popOut(out, n, act);
            { char b[40]; sprintf(b, " ; discard '%c'", pop()); strcat(act, b); }
        } else if (ttype[i] == UNARY) {
            if (c == '-') { push(NEG); strcpy(act, "Unary minus -> push '~'"); }
            else          { strcpy(act, "Unary plus -> ignored"); }
        } else {
            char pops[80] = "";
            while (!isEmpty() && isStackOp(peek()) &&
                   (prec(peek()) > prec(c) ||
                   (prec(peek()) == prec(c) && !rightAssoc(c)))) {
                popOut(out, n, pops);
            }
            push(c);
            if (pops[0]) sprintf(act, "Pop%s (higher/equal precedence), push '%c'", pops, c);
            else         sprintf(act, "Operator -> push '%c'", c);
        }
        if (trace) row(step++, tokens[i], act, out, *n);
    }

    strcpy(act, "End -> pop remaining:");
    while (!isEmpty()) popOut(out, n, act);
    if (trace) {
        row(step, "(end)", act, out, *n);
        printf(LINE);
    }
}

/* ---------- postfix evaluation with live value stack ---------- */
typedef struct { char name[TLEN]; double val; } Var;

int askValue(const char *name, double *v) {
    char buf[128], *end;
    for (;;) {
        printf("  " GRN "  value of %s = " RST, name);
        if (!readLine(buf, sizeof buf)) return 0;
        *v = strtod(buf, &end);
        if (end != buf && *end == '\0') return 1;
        printf("  " RED "  Please enter a number.\n" RST);
    }
}

void evaluatePostfix(void) {
    double st[MAX], v;
    Var    vars[MAX];
    int    nv = 0, sp = -1, i, k;
    char   act[80], sb[600], b[40];

    printf("\n  " CYN "Enter values for the variables (numbers are used as they are):" RST "\n");

    /* ask for variable values up-front, in order of appearance */
    for (i = 0; i < npost; i++) {
        const char *t = post[i];
        if (isalnum((unsigned char)t[0]) && !allDigits(t)) {
            for (k = 0; k < nv; k++) if (strcmp(vars[k].name, t) == 0) break;
            if (k == nv) {
                if (!askValue(t, &v)) { printf("  " RED "Input ended.\n" RST); return; }
                strcpy(vars[nv].name, t); vars[nv++].val = v;
            }
        }
    }

    printf("\n  " CYN "%-8s %-28s %s" RST "\n", "TOKEN", "ACTION", "VALUE STACK");
    printf("  " DIM "-------------------------------------------------------------" RST "\n");

    for (i = 0; i < npost; i++) {
        const char *t = post[i];
        if (isalnum((unsigned char)t[0])) {
            if (allDigits(t)) v = atof(t);
            else {
                for (k = 0; k < nv; k++) if (strcmp(vars[k].name, t) == 0) break;
                v = vars[k].val;
            }
            st[++sp] = v;
            sprintf(act, "Push %g", v);
        } else if (t[0] == NEG) {
            st[sp] = 0.0 - st[sp];
            strcpy(act, "Negate top");
        } else {
            double bb = st[sp--], a = st[sp--], r = 0;
            switch (t[0]) {
                case '+': r = a + bb; break;
                case '-': r = a - bb; break;
                case '*': r = a * bb; break;
                case '^': r = pow(a, bb); break;
                case '/':
                    if (bb == 0) { printf("\n  " RED "X Math error: division by zero (%g / 0)\n" RST, a); return; }
                    r = a / bb; break;
                case '%':
                    if (bb == 0) { printf("\n  " RED "X Math error: modulo by zero (%g %% 0)\n" RST, a); return; }
                    r = fmod(a, bb); break;
            }
            if (r == 0) r = 0.0;          /* avoid printing -0 */
            st[++sp] = r;
            sprintf(act, "%g %c %g = %g", a, t[0], bb, r);
        }
        sb[0] = '[';  sb[1] = '\0';
        for (k = 0; k <= sp; k++) { sprintf(b, k ? " %g" : "%g", st[k]); strcat(sb, b); }
        strcat(sb, "]");
        printf("  " YEL "%-8s" RST " %-28s " MAG "%s" RST "\n", t, act, sb);
    }
    printf("\n  " GRN "Result = %g" RST "\n", st[sp]);
}

/* ---------- expression tree ---------- */
typedef struct Node { char val[TLEN]; struct Node *l, *r; } Node;
Node *root = NULL;

Node *newNode(const char *s) {
    Node *n = (Node *)calloc(1, sizeof(Node));
    strcpy(n->val, s);
    return n;
}

/* unary minus keeps its single child in ->l */
Node *buildTree(void) {
    Node *ns[MAX]; int sp = -1, i;
    for (i = 0; i < npost; i++) {
        Node *n = newNode(post[i]);
        if (post[i][0] == NEG) {
            n->l = ns[sp--];
        } else if (isOper(post[i][0]) && post[i][1] == '\0') {
            n->r = ns[sp--];
            n->l = ns[sp--];
        }
        ns[++sp] = n;
    }
    return ns[sp];
}

void preorder(Node *n)  { if (n) { printf("%s ", n->val); preorder(n->l); preorder(n->r); } }
void inorder(Node *n) {
    if (!n) return;
    if (n->val[0] == NEG && !n->r) { printf("~ "); inorder(n->l); return; }
    inorder(n->l); printf("%s ", n->val); inorder(n->r);
}
void postorder(Node *n) { if (n) { postorder(n->l); postorder(n->r); printf("%s ", n->val); } }

void drawTree(Node *n, int depth) {          /* right child on top, left at bottom */
    if (!n) return;
    drawTree(n->r, depth + 1);
    printf("  %*s%s\n", depth * 6, "", n->val);
    drawTree(n->l, depth + 1);
}

void freeTree(Node *n) { if (n) { freeTree(n->l); freeTree(n->r); free(n); } }

/* ---------- menu actions ---------- */
void readExpression(void) {
    char line[MAX * 2];

    haveExpr = 0;
    freeTree(root); root = NULL;

    printf("\n" GRN "  Enter infix expression > " RST);
    if (!readLine(line, sizeof line)) return;
    strcpy(src, line);

    if (tokenize() && validate()) {
        char o[MAX * TLEN];
        printf("\n  " GRN "OK Valid expression" RST "  (brackets balanced, syntax OK)\n");
        toPostfix(post, &npost, 1);                    /* trace table */
        root = buildTree();
        joinTokens(o, post, npost);
        printf("\n  " CYN "Infix   : " RST "%s\n", src);
        printf("  " GRN "Postfix : %s" RST "\n", o);
        printf("  " GRN "Prefix  : " RST); preorder(root); printf("\n");
        haveExpr = 1;
        okCount++;
    } else {
        badCount++;
    }
}

void showTree(void) {
    printf("\n  Preorder  : "); preorder(root);  printf("\n");
    printf("  Inorder   : "); inorder(root);   printf("   " DIM "(without brackets)" RST "\n");
    printf("  Postorder : "); postorder(root); printf("\n");
    printf("\n  " CYN "Tree (root at left, right child on top):" RST "\n");
    drawTree(root, 0);
}

void banner(void) {
    printf(CYN
    "\n  +--------------------------------------------------+\n"
    "  |     INFIX -> POSTFIX / PREFIX  CONVERTER         |\n"
    "  |   operators: + - * / %% ^    brackets: () {} []   |\n"
    "  |   unary signs (-a, +b), evaluation, expr. tree   |\n"
    "  +--------------------------------------------------+\n" RST
    DIM "  In postfix/prefix output, '~' means unary minus.\n" RST);
}

int main(void) {
    char line[64];
    int choice;

    banner();
    for (;;) {
        printf("\n" CYN "  ===== MENU =====" RST "\n");
        printf("   1. Enter infix expression (validate + convert + table)\n");
        printf("   2. Evaluate the expression\n");
        printf("   3. Expression tree (Preorder / Inorder / Postorder)\n");
        printf("   4. Exit\n");
        printf("  Choice > ");
        if (!readLine(line, sizeof line)) break;
        choice = atoi(line);

        if (choice == 1) readExpression();
        else if (choice == 2) { if (haveExpr) evaluatePostfix(); else printf("  Enter a valid expression first (option 1).\n"); }
        else if (choice == 3) { if (haveExpr) showTree();        else printf("  Enter a valid expression first (option 1).\n"); }
        else if (choice == 4) break;
        else printf("  Invalid choice.\n");
    }
    freeTree(root);
    printf("\n  " MAG "Session summary: %d converted, %d rejected. Goodbye!" RST "\n\n", okCount, badCount);
    return 0;
}
