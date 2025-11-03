#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>

#define MAX_EXPR_LEN 256
#define MAX_PATH_LEN 512

#define STUDENT_NAME "Chingiz"
#define STUDENT_LASTNAME "Bakhshaliyev"
#define STUDENT_ID "241ADB067"

typedef enum {
    TOKEN_NUMBER,
    TOKEN_OPERATOR,
    TOKEN_END,
    TOKEN_ERROR
} TokenType;

typedef struct {
    TokenType type;
    double value;
    char op;
    int position;
} Token;

static const char *expression;
static int cursor = 0;
static int expr_len = 0;

static Token next_token(void);
static double parse_expression(int *error_pos);
static double parse_term(int *error_pos);
static double parse_factor(int *error_pos);
static int is_operator(char c);
static void trim_line(char *str);
static void evaluate_file(const char *filepath, const char *outdir);
static void evaluate_directory(const char *dirpath, const char *outdir);
static void make_output_folder(const char *basename, char *output_path);

static Token next_token(void) {
    Token tok = {TOKEN_END, 0, 0, cursor + 1};
    while (cursor < expr_len && isspace(expression[cursor]))
        cursor++;
    if (cursor >= expr_len) return tok;
    char c = expression[cursor];
    if (isdigit(c) || c == '.' || ((c == '+' || c == '-') && isdigit(expression[cursor + 1]))) {
        int start = cursor, dots = 0;
        if (c == '+' || c == '-') cursor++;
        while (cursor < expr_len && (isdigit(expression[cursor]) || expression[cursor] == '.')) {
            if (expression[cursor] == '.') dots++;
            cursor++;
        }
        if (dots > 1) {
            tok.type = TOKEN_ERROR;
            tok.position = start + 1;
            return tok;
        }
        char buf[64];
        int len = cursor - start;
        strncpy(buf, expression + start, len);
        buf[len] = '\0';
        tok.type = TOKEN_NUMBER;
        tok.value = atof(buf);
        return tok;
    }
    if (is_operator(c)) {
        tok.type = TOKEN_OPERATOR;
        tok.op = c;
        cursor++;
        return tok;
    }
    tok.type = TOKEN_ERROR;
    tok.position = cursor + 1;
    return tok;
}

static int is_operator(char c) {
    return (c == '+' || c == '-' || c == '*');
}

static double parse_expression(int *error_pos) {
    double value = parse_term(error_pos);
    if (*error_pos) return 0;
    while (1) {
        int prev_cursor = cursor;
        Token t = next_token();
        if (t.type == TOKEN_OPERATOR && (t.op == '+' || t.op == '-')) {
            double rhs = parse_term(error_pos);
            if (*error_pos) return 0;
            value = (t.op == '+') ? value + rhs : value - rhs;
        } else {
            cursor = prev_cursor;
            return value;
        }
    }
}

static double parse_term(int *error_pos) {
    double value = parse_factor(error_pos);
    if (*error_pos) return 0;
    while (1) {
        int prev_cursor = cursor;
        Token t = next_token();
        if (t.type == TOKEN_OPERATOR && t.op == '*') {
            double rhs = parse_factor(error_pos);
            if (*error_pos) return 0;
            value *= rhs;
        } else {
            cursor = prev_cursor;
            return value;
        }
    }
}

static double parse_factor(int *error_pos) {
    Token t = next_token();
    if (t.type == TOKEN_NUMBER) return t.value;
    *error_pos = t.position;
    return 0;
}

static void trim_line(char *s) {
    char *p = s;
    while (isspace(*p)) p++;
    memmove(s, p, strlen(p) + 1);
    int end = strlen(s) - 1;
    while (end >= 0 && isspace(s[end])) s[end--] = '\0';
}

static void make_output_folder(const char *base, char *outpath) {
    sprintf(outpath, "%s_%s_%s_%s", base, STUDENT_NAME, STUDENT_LASTNAME, STUDENT_ID);
#ifdef _WIN32
    mkdir(outpath);
#else
    mkdir(outpath, 0755);
#endif
}

static void evaluate_file(const char *filepath, const char *outdir) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        fprintf(stderr, "Error: Cannot open file '%s'\n", filepath);
        return;
    }
    char line[MAX_EXPR_LEN];
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return;
    }
    fclose(fp);
    trim_line(line);
    expression = line;
    cursor = 0;
    expr_len = strlen(expression);
    int err_pos = 0;
    double result = parse_expression(&err_pos);
    Token t = next_token();
    if (!err_pos && t.type != TOKEN_END) err_pos = t.position;
    const char *filename = strrchr(filepath, '/');
    filename = filename ? filename + 1 : filepath;
    char namebuf[MAX_PATH_LEN];
    const char *dot = strrchr(filename, '.');
    int n = dot ? (int)(dot - filename) : strlen(filename);
    strncpy(namebuf, filename, n);
    namebuf[n] = '\0';
    char outpath[MAX_PATH_LEN];
    sprintf(outpath, "%s/%s_%s_%s_%s.txt", outdir, namebuf, STUDENT_NAME, STUDENT_LASTNAME, STUDENT_ID);
    FILE *out = fopen(outpath, "w");
    if (!out) {
        fprintf(stderr, "Error: Cannot create '%s'\n", outpath);
        return;
    }
    if (err_pos)
        fprintf(out, "ERROR:%d\n", err_pos);
    else
        fprintf(out, "%.6g\n", result);
    fclose(out);
}

static void evaluate_directory(const char *dirpath, const char *outdir) {
    DIR *dir = opendir(dirpath);
    if (!dir) {
        fprintf(stderr, "Error: Cannot open directory '%s'\n", dirpath);
        return;
    }
    struct dirent *entry;
    char filepath[MAX_PATH_LEN];
    while ((entry = readdir(dir)) != NULL) {
        if (strstr(entry->d_name, ".txt")) {
            snprintf(filepath, sizeof(filepath), "%s/%s", dirpath, entry->d_name);
            evaluate_file(filepath, outdir);
        }
    }
    closedir(dir);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: calc [-d DIR | --dir DIR] [-o OUTDIR | --output-dir OUTDIR] input.txt\n");
        return 1;
    }
    char indir[MAX_PATH_LEN] = "";
    char outdir[MAX_PATH_LEN] = "";
    char infile[MAX_PATH_LEN] = "";
    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--dir") == 0) && i + 1 < argc)
            strcpy(indir, argv[++i]);
        else if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output-dir") == 0) && i + 1 < argc)
            strcpy(outdir, argv[++i]);
        else
            strcpy(infile, argv[i]);
    }
    if (strlen(outdir) == 0) {
        char base[MAX_PATH_LEN];
        if (strlen(indir)) {
            const char *p = strrchr(indir, '/');
            sprintf(base, "%s", p ? p + 1 : indir);
        } else {
            const char *p = strrchr(infile, '/');
            sprintf(base, "%s", p ? p + 1 : infile);
        }
        char *dot = strrchr(base, '.');
        if (dot) *dot = '\0';
        make_output_folder(base, outdir);
    } else {
#ifdef _WIN32
        mkdir(outdir);
#else
        mkdir(outdir, 0755);
#endif
    }
    if (strlen(indir))
        evaluate_directory(indir, outdir);
    else
        evaluate_file(infile, outdir);
    return 0;
}


