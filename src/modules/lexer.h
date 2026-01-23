#ifndef LEXER_H
#define LEXER_H

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

#include "vm/mem.h"

#define INTERN_BUCKETS 1024

typedef struct InternEntry {
  uint64_t hash;
  const char* str;
  size_t len;
  struct InternEntry* next;
} InternEntry;

static InternEntry* intern_buckets[INTERN_BUCKETS];

static inline uint64_t intern_hash(const char* str, size_t len) {
  uint64_t hash = 14695981039346656037ULL;
  size_t i = 0;
  for (; i + 8 <= len; i += 8) {
    uint64_t word;
    memcpy(&word, str + i, 8);
    hash ^= word;
    hash *= 1099511628211ULL;
  }
  for (; i < len; i++) {
    hash ^= (uint8_t)str[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static const char* intern_string(Arena* a, const char* str, size_t len) {
  uint64_t h = intern_hash(str, len);
  uint32_t bucket = (uint32_t)(h & (INTERN_BUCKETS - 1));
  
  for (InternEntry* e = intern_buckets[bucket]; e; e = e->next) {
    if (e->hash == h && e->len == len && memcmp(e->str, str, len) == 0) {
      return e->str;
    }
  }
  
  InternEntry* entry = ARENA_NEW(a, InternEntry);
  char* copy = ARENA_NEW_N(a, char, len + 1);
  memcpy(copy, str, len);
  copy[len] = '\0';
  
  entry->str = copy;
  entry->len = len;
  entry->hash = h;
  entry->next = intern_buckets[bucket];
  intern_buckets[bucket] = entry;
  
  return entry->str;
}

static const char* INTERN_VOID = NULL;
static const char* INTERN_FUNC = NULL;
static const char* INTERN_RETURN = NULL;
static const char* INTERN_IF = NULL;
static const char* INTERN_ELSE = NULL;
static const char* INTERN_WHILE = NULL;
static const char* INTERN_LET = NULL;
static const char* INTERN_CONST = NULL;
static const char* INTERN_TRUE = NULL;
static const char* INTERN_FALSE = NULL;

typedef enum {
  PROP_UNKNOWN = 0,
  PROP_LENGTH,
  PROP_MAX
} PropID;

static const char* prop_interns[PROP_MAX] = {0};

static inline PropID prop_id(const char* name) {
  for (int i = 1; i < PROP_MAX; i++) {
    if (prop_interns[i] == name) return (PropID)i;
  }
  return PROP_UNKNOWN;
}

static void intern_init(Arena* a) {
  if (INTERN_VOID) return;
  
  INTERN_VOID = intern_string(a, "void", 4);
  INTERN_FUNC = intern_string(a, "function", 2);
  INTERN_RETURN = intern_string(a, "return", 6);
  INTERN_IF = intern_string(a, "if", 2);
  INTERN_ELSE = intern_string(a, "else", 4);
  INTERN_WHILE = intern_string(a, "while", 5);
  INTERN_LET = intern_string(a, "let", 3);
  INTERN_CONST = intern_string(a, "const", 5);
  INTERN_TRUE = intern_string(a, "true", 4);
  INTERN_FALSE = intern_string(a, "false", 5);
  
  prop_interns[PROP_LENGTH] = intern_string(a, "length", 6);
}

typedef enum {
  TOK_EOF = 0,
  TOK_ERR,
  
  // keywords
  TOK_FUNC = 10,
  TOK_RETURN,
  TOK_IF,
  TOK_ELSE,
  TOK_WHILE,
  TOK_LET,
  TOK_CONST,
  TOK_VOID,
  
  // literals
  TOK_IDENT = 30,
  TOK_NUMBER,
  TOK_STRING,
  TOK_TRUE,
  TOK_FALSE,
  TOK_TEMPLATE_START,
  TOK_TEMPLATE_MIDDLE,
  TOK_TEMPLATE_END,
  TOK_TEMPLATE_FULL,
  
  // delimiters
  TOK_LPAREN = 40,
  TOK_RPAREN, TOK_LBRACE,
  TOK_RBRACE, TOK_LBRACKET,
  TOK_RBRACKET, TOK_COMMA,
  TOK_SEMICOLON, TOK_DOT,
  TOK_COLON,
  
  // binary operators
  TOK_PLUS = 50,
  TOK_MINUS,
  TOK_STAR,
  TOK_SLASH,
  TOK_PERCENT,
  
  // comparison operators
  TOK_EQEQ,
  TOK_LT,
  TOK_GT,
  TOK_LTEQ,
  TOK_GTEQ,
  
  // compound assignments
  TOK_PLUSEQ,
  TOK_MINUSEQ,
  TOK_STAREQ,
  TOK_SLASHEQ,
  
  // increment/decrement
  TOK_PLUSPLUS,
  TOK_MINUSMINUS,
  
  // assignment
  TOK_EQ,
} TokenType;

#define IS_BINARY_OP(t)      ((t) >= TOK_PLUS && (t) <= TOK_PERCENT)
#define IS_COMPARISON_OP(t)  ((t) >= TOK_EQEQ && (t) <= TOK_GTEQ)
#define IS_COMPOUND_ASSIGN(t) ((t) >= TOK_PLUSEQ && (t) <= TOK_SLASHEQ)
#define IS_INCDEC(t)         ((t) >= TOK_PLUSPLUS && (t) <= TOK_MINUSMINUS)

#define K(s, t) if (len == sizeof(s)-1 && memcmp(str, s, sizeof(s)-1) == 0) return t

static TokenType parse_keyword(const char* str, size_t len) {
  if (len == 0) return TOK_IDENT;
  
  switch (str[0]) {
    case 'c':
      K("const", TOK_CONST);
      break;
    case 'e':
      K("else", TOK_ELSE);
      break;
    case 'f':
      K("function", TOK_FUNC);
      K("false", TOK_FALSE);
      break;
    case 'i':
      K("if", TOK_IF);
      break;
    case 'l':
      K("let", TOK_LET);
      break;
    case 'r':
      K("return", TOK_RETURN);
      break;
    case 't':
      K("true", TOK_TRUE);
      break;
    case 'v':
      K("void", TOK_VOID);
      break;
    case 'w':
      K("while", TOK_WHILE);
      break;
  }
  return TOK_IDENT;
}

#undef K

enum {
  C_OTHER = 0,
  C_SPACE,      // ' ', '\t', '\r'
  C_NEWLINE,    // '\n'
  C_SLASH,      // '/' (potential comment start)
};

static const uint8_t char_class[128] = {
  [' '] = C_SPACE, ['\t'] = C_SPACE, ['\r'] = C_SPACE,
  ['\n'] = C_NEWLINE,
  ['/'] = C_SLASH,
};

static const char escape_table[256] = {
  ['n'] = '\n', ['t'] = '\t', ['r'] = '\r',
  ['\\'] = '\\', ['"'] = '"', ['\''] = '\'', ['0'] = '\0',
};

static int skiptonext(const char* code, int len, int pos, int* had_newline) {
  const char* p = code + pos;
  const char* end = code + len;
  int saw_nl = 0;
  
  static void* dispatch[] = { &&L_OTHER, &&L_SPACE, &&L_NEWLINE, &&L_SLASH };
  #define CLASSIFY(c) ((unsigned char)(c) < 128 ? char_class[(unsigned char)(c)] : C_OTHER)
  
  if (p >= end) goto L_DONE;
  goto *dispatch[CLASSIFY(*p)];
  
L_SPACE:
  p++;
  if (p >= end) goto L_DONE;
  goto *dispatch[CLASSIFY(*p)];
  
L_NEWLINE:
  saw_nl = 1;
  p++;
  if (p >= end) goto L_DONE;
  goto *dispatch[CLASSIFY(*p)];
  
L_SLASH:
  if (p + 1 >= end) goto L_OTHER;
  if (p[1] == '/') {
    p += 2;
    while (p < end && *p != '\n') p++;
    if (p < end) { saw_nl = 1; p++; }
    if (p >= end) goto L_DONE;
    goto *dispatch[CLASSIFY(*p)];
  }
  if (p[1] == '*') {
    p += 2;
    while (p + 1 < end) {
      if (*p == '*' && p[1] == '/') { p += 2; break; }
      if (*p == '\n') saw_nl = 1;
      p++;
    }
    if (p >= end) goto L_DONE;
    goto *dispatch[CLASSIFY(*p)];
  }
  
L_OTHER:
L_DONE:
  if (had_newline) *had_newline = saw_nl;
  return (int)(p - code);
  
  #undef CLASSIFY
}

typedef struct {
  char* value;
  int num_value;
  TokenType type;
  int line;
  int col;
} Token;

static const uint8_t single_char_tok[128] = {
  ['('] = TOK_LPAREN,
  [')'] = TOK_RPAREN,
  ['{'] = TOK_LBRACE,
  ['}'] = TOK_RBRACE,
  ['['] = TOK_LBRACKET,
  [']'] = TOK_RBRACKET,
  [','] = TOK_COMMA,
  [';'] = TOK_SEMICOLON,
  ['.'] = TOK_DOT,
  [':'] = TOK_COLON,
};

typedef struct {
  const char* src;
  Arena* arena;
  int pos;
  int len;
  int line;
  int col;
  uint8_t consumed;
  uint8_t in_template;
  int template_depth;
  Token current;
  const char* error;
} Lexer;

typedef struct {
  Arena* arena;
  char* data;
  size_t len;
  size_t cap;
} StringBuilder;

static void sb_init(StringBuilder* sb, Arena* a) {
  sb->arena = a;
  sb->cap = 64;
  sb->len = 0;
  sb->data = ARENA_NEW_N(a, char, sb->cap);
  sb->data[0] = '\0';
}

static void sb_append_n(StringBuilder* sb, const char* str, size_t str_len) {
  if (sb->len + str_len + 1 > sb->cap) {
    size_t new_cap = sb->cap;
    while (new_cap < sb->len + str_len + 1) new_cap *= 2;
    sb->data = ARENA_GROW(sb->arena, sb->data, sb->len, new_cap, char);
    sb->cap = new_cap;
  }
  memcpy(sb->data + sb->len, str, str_len);
  sb->len += str_len;
  sb->data[sb->len] = '\0';
}

static void sb_append(StringBuilder* sb, const char* str) {
  sb_append_n(sb, str, strlen(str));
}

static void sb_append_char(StringBuilder* sb, char c) {
  if (sb->len + 2 > sb->cap) {
    size_t new_cap = sb->cap * 2;
    sb->data = ARENA_GROW(sb->arena, sb->data, sb->len, new_cap, char);
    sb->cap = new_cap;
  }
  sb->data[sb->len++] = c;
  sb->data[sb->len] = '\0';
}

static void skip_whitespace(Lexer* lex) {
  int old_pos = lex->pos;
  int had_newline = 0;
  lex->pos = skiptonext(lex->src, lex->len, lex->pos, &had_newline);
  
  for (int i = old_pos; i < lex->pos; i++) {
    if (lex->src[i] == '\n') {
      lex->line++;
      lex->col = 1;
    } else {
      lex->col++;
    }
  }
}

static Token scan_token(Lexer* lex) {
  skip_whitespace(lex);
  Token tok = {0};
  tok.line = lex->line;
  tok.col = lex->col;
  
  if (lex->pos >= lex->len || !lex->src[lex->pos]) {
    tok.type = TOK_EOF;
    return tok;
  }
  
  unsigned char c = (unsigned char)lex->src[lex->pos];
  
  if (lex->in_template && c == '{') {
    lex->template_depth++;
  }
  
  if (lex->in_template && c == '}') {
    if (lex->template_depth == 1) {
      lex->pos++;
      lex->template_depth = 0;
      
      StringBuilder sb;
      sb_init(&sb, lex->arena);
      
      while (lex->pos < lex->len) {
        char ch = lex->src[lex->pos];
        
        if (ch == '`') {
          lex->pos++;
          tok.value = sb.data;
          tok.type = TOK_TEMPLATE_END;
          lex->in_template = 0;
          return tok;
        }
        
        if (ch == '$' && lex->pos + 1 < lex->len && lex->src[lex->pos + 1] == '{') {
          lex->pos += 2;
          tok.value = sb.data;
          tok.type = TOK_TEMPLATE_MIDDLE;
          lex->template_depth = 1;
          return tok;
        }
        
        if (ch == '\\' && lex->pos + 1 < lex->len) {
          lex->pos++;
          char esc = lex->src[lex->pos];
          switch (esc) {
            case 'n': sb_append_char(&sb, '\n'); break;
            case 't': sb_append_char(&sb, '\t'); break;
            case 'r': sb_append_char(&sb, '\r'); break;
            case '\\': sb_append_char(&sb, '\\'); break;
            case '`': sb_append_char(&sb, '`'); break;
            case '$': sb_append_char(&sb, '$'); break;
            default: sb_append_char(&sb, esc); break;
          }
          lex->pos++;
        } else {
          if (ch == '\n') {
            lex->line++;
            lex->col = 0;
          }
          sb_append_char(&sb, ch);
          lex->pos++;
        }
      }
      
      lex->error = arena_strdup(lex->arena, "unterminated template string");
      tok.type = TOK_ERR;
      return tok;
    }
    lex->template_depth--;
  }
  
  if (c < 128 && single_char_tok[c]) {
    tok.type = (TokenType)single_char_tok[c];
    lex->pos++;
    return tok;
  }
  
  if (isalpha(c) || c == '_') {
    int start = lex->pos;
    while (isalnum(lex->src[lex->pos]) || lex->src[lex->pos] == '_') lex->pos++;
    int len = lex->pos - start;
    
    tok.value = (char*)intern_string(lex->arena, &lex->src[start], len);
    
    if (tok.value == INTERN_VOID) { tok.type = TOK_VOID; return tok; }
    if (tok.value == INTERN_FUNC) { tok.type = TOK_FUNC; return tok; }
    if (tok.value == INTERN_RETURN) { tok.type = TOK_RETURN; return tok; }
    if (tok.value == INTERN_IF) { tok.type = TOK_IF; return tok; }
    if (tok.value == INTERN_ELSE) { tok.type = TOK_ELSE; return tok; }
    if (tok.value == INTERN_WHILE) { tok.type = TOK_WHILE; return tok; }
    if (tok.value == INTERN_LET) { tok.type = TOK_LET; return tok; }
    if (tok.value == INTERN_CONST) { tok.type = TOK_CONST; return tok; }
    if (tok.value == INTERN_TRUE) { tok.type = TOK_TRUE; return tok; }
    if (tok.value == INTERN_FALSE) { tok.type = TOK_FALSE; return tok; }
    
    tok.type = parse_keyword(tok.value, len);
    return tok;
  }
  
  if (isdigit(c)) {
    int start = lex->pos;
    while (isdigit(lex->src[lex->pos])) lex->pos++;
    
    tok.type = TOK_NUMBER;
    tok.num_value = atoi(&lex->src[start]);
    
    return tok;
  }
  
  if (c == '"' || c == '\'') {
    char quote = c;
    lex->pos++;
    
    const char* start = lex->src + lex->pos;
    const char* end = lex->src + lex->len;
    const char* p = start;
    
    while (p < end && *p != quote && *p != '\\') {
      if (*p == '\n') lex->line++;
      p++;
    }
    
    if (p >= end || *p == quote) {
      int len = (int)(p - start);
      tok.value = ARENA_NEW_N(lex->arena, char, len + 1);
      memcpy(tok.value, start, len);
      tok.value[len] = '\0';
      tok.type = TOK_STRING;
      lex->pos = (int)(p - lex->src);
      if (lex->pos < lex->len) lex->pos++;
      return tok;
    }
    
    StringBuilder sb;
    sb_init(&sb, lex->arena);
    sb_append_n(&sb, start, (int)(p - start));
    lex->pos = (int)(p - lex->src);
    
    while (lex->pos < lex->len && lex->src[lex->pos] != quote) {
      char ch = lex->src[lex->pos];
      
      if (ch == '\\' && lex->pos + 1 < lex->len) {
        lex->pos++;
        unsigned char esc = (unsigned char)lex->src[lex->pos];
        char mapped = escape_table[esc];
        sb_append_char(&sb, mapped ? mapped : (char)esc);
        lex->pos++;
      } else {
        if (ch == '\n') lex->line++;
        sb_append_char(&sb, ch);
        lex->pos++;
      }
    }
    
    tok.value = sb.data;
    tok.type = TOK_STRING;
    
    if (lex->pos < lex->len) lex->pos++;
    return tok;
  }
  
  if (c == '`') {
    lex->pos++;
    StringBuilder sb;
    sb_init(&sb, lex->arena);
    
    while (lex->pos < lex->len) {
      char ch = lex->src[lex->pos];
      
      if (ch == '`') {
        lex->pos++;
        tok.value = sb.data;
        tok.type = lex->in_template ? TOK_TEMPLATE_END : TOK_TEMPLATE_FULL;
        lex->in_template = 0;
        return tok;
      }
      
      if (ch == '$' && lex->pos + 1 < lex->len && lex->src[lex->pos + 1] == '{') {
        lex->pos += 2;
        tok.value = sb.data;
        tok.type = lex->in_template ? TOK_TEMPLATE_MIDDLE : TOK_TEMPLATE_START;
        lex->in_template = 1;
        lex->template_depth = 1;
        return tok;
      }
      
      if (ch == '\\' && lex->pos + 1 < lex->len) {
        lex->pos++;
        char esc = lex->src[lex->pos];
        switch (esc) {
          case 'n': sb_append_char(&sb, '\n'); break;
          case 't': sb_append_char(&sb, '\t'); break;
          case 'r': sb_append_char(&sb, '\r'); break;
          case '\\': sb_append_char(&sb, '\\'); break;
          case '`': sb_append_char(&sb, '`'); break;
          case '$': sb_append_char(&sb, '$'); break;
          default: sb_append_char(&sb, esc); break;
        }
        lex->pos++;
      } else {
        if (ch == '\n') {
          lex->line++;
          lex->col = 0;
        }
        sb_append_char(&sb, ch);
        lex->pos++;
      }
    }
    
    lex->error = arena_strdup(lex->arena, "unterminated template string");
    tok.type = TOK_ERR;
    return tok;
  }
  
  if (c == '+') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '+') {
      lex->pos++;
      tok.type = TOK_PLUSPLUS;
    } else if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_PLUSEQ;
    } else {
      tok.type = TOK_PLUS;
    }
    return tok;
  }
  
  if (c == '-') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '-') {
      lex->pos++;
      tok.type = TOK_MINUSMINUS;
    } else if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_MINUSEQ;
    } else {
      tok.type = TOK_MINUS;
    }
    return tok;
  }
  
  if (c == '*') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_STAREQ;
    } else {
      tok.type = TOK_STAR;
    }
    return tok;
  }
  
  if (c == '/') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_SLASHEQ;
    } else {
      tok.type = TOK_SLASH;
    }
    return tok;
  }
  
  if (c == '%') {
    lex->pos++;
    tok.type = TOK_PERCENT;
    return tok;
  }
  
  if (c == '=') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_EQEQ;
    } else {
      tok.type = TOK_EQ;
    }
    return tok;
  }
  
  if (c == '<') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_LTEQ;
    } else {
      tok.type = TOK_LT;
    }
    return tok;
  }
  
  if (c == '>') {
    lex->pos++;
    if (lex->pos < lex->len && lex->src[lex->pos] == '=') {
      lex->pos++;
      tok.type = TOK_GTEQ;
    } else {
      tok.type = TOK_GT;
    }
    return tok;
  }
  
  char err_buf[64];
  if (c >= 32 && c < 127) snprintf(err_buf, sizeof(err_buf), "unexpected character '%c' at line %d, col %d", c, lex->line, lex->col);
  else snprintf(err_buf, sizeof(err_buf), "unexpected character 0x%02x at line %d, col %d", c, lex->line, lex->col);
  
  lex->error = arena_strdup(lex->arena, err_buf);
  tok.type = TOK_ERR;
  lex->pos++;
  
  return tok;
}

static Token next_token(Lexer* lex) {
  if (!lex->consumed) return lex->current;
  lex->consumed = 0;
  lex->current = scan_token(lex);
  return lex->current;
}

static void lexer_advance(Lexer* lex) {
  lex->consumed = 1;
  next_token(lex);
}

static inline TokenType lexer_peek(Lexer* lex) {
  return next_token(lex).type;
}

__attribute__((unused))
static TokenType lexer_lookahead(Lexer* lex) {
  int saved_pos = lex->pos;
  Token saved = lex->current;
  uint8_t saved_consumed = lex->consumed;
  
  lex->consumed = 1;
  next_token(lex);
  lex->consumed = 1;
  Token ahead = next_token(lex);
  
  lex->pos = saved_pos;
  lex->current = saved;
  lex->consumed = saved_consumed;
  
  return ahead.type;
}

char* parse_qualified_name(Lexer* lex) {
  if (lex->current.type != TOK_IDENT) return NULL;
  
  StringBuilder sb;
  sb_init(&sb, lex->arena);
  sb_append(&sb, lex->current.value);
  lexer_advance(lex);
  
  while (lex->current.type == TOK_DOT) {
    int saved_pos = lex->pos;
    Token saved = lex->current;
    uint8_t saved_consumed = lex->consumed;
    
    lexer_advance(lex);
    if (lex->current.type != TOK_IDENT) break;
    
    const char* next = intern_string(lex->arena, lex->current.value, strlen(lex->current.value));
    if (prop_id(next) != PROP_UNKNOWN) {
      lex->pos = saved_pos;
      lex->current = saved;
      lex->consumed = saved_consumed;
      break;
    }
    
    sb_append(&sb, ".");
    sb_append(&sb, lex->current.value);
    lexer_advance(lex);
  }
  
  return sb.data;
}

Lexer* lexer_create(Arena* a, const char* src) {
  intern_init(a);
  
  Lexer* lex = ARENA_NEW(a, Lexer);
  lex->src = src;
  lex->arena = a;
  lex->pos = 0;
  lex->len = (int)strlen(src);
  lex->line = 1;
  lex->col = 1;
  lex->consumed = 1;
  lex->in_template = 0;
  lex->template_depth = 0;
  lex->error = NULL;
  lex->current = next_token(lex);
  return lex;
}

#endif
