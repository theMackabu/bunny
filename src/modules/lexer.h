#ifndef LEXER_H
#define LEXER_H

#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef enum {
  TOK_EOF = 0,
  
  // keywords
  TOK_FN = 10,
  TOK_RETURN,
  
  // literals
  TOK_IDENT = 20,
  TOK_NUMBER,
  
  // delimiters
  TOK_LPAREN = 30,
  TOK_RPAREN, TOK_LBRACE,
  TOK_RBRACE, TOK_COMMA,
  TOK_SEMICOLON, TOK_DOT,
  
  // operators
  TOK_PLUS = 40
} TokenType;

typedef struct {
  char* value;
  int num_value;
  TokenType type;
} Token;

typedef struct {
  const char* src;
  int pos;
  Token current;
} Lexer;

typedef struct {
  char* data;
  size_t len;
  size_t cap;
} StringBuilder;

static void sb_init(StringBuilder* sb) {
  sb->cap = 64;
  sb->len = 0;
  sb->data = malloc(sb->cap);
  sb->data[0] = '\0';
}

static void sb_append(StringBuilder* sb, const char* str) {
  size_t str_len = strlen(str);
  if (sb->len + str_len + 1 > sb->cap) {
    while (sb->cap < sb->len + str_len + 1) sb->cap *= 2;
    sb->data = realloc(sb->data, sb->cap);
  }
  memcpy(sb->data + sb->len, str, str_len + 1);
  sb->len += str_len;
}

static void skip_whitespace(Lexer* lex) {
  while (lex->src[lex->pos] && isspace(lex->src[lex->pos])) lex->pos++;
}

static Token next_token(Lexer* lex) {
  skip_whitespace(lex);
  Token tok = {0};
  
  if (!lex->src[lex->pos]) {
    tok.type = TOK_EOF;
    return tok;
  }
  
  char c = lex->src[lex->pos];
  
  if (isalpha(c)) {
    int start = lex->pos;
    while (isalnum(lex->src[lex->pos]) || lex->src[lex->pos] == '_') lex->pos++;
    int len = lex->pos - start;
    
    tok.value = malloc(len + 1);
    strncpy(tok.value, &lex->src[start], len);
    tok.value[len] = '\0';
    
    tok.type = TOK_IDENT;
    if (len == 2 && tok.value[0] == 'f' && tok.value[1] == 'n') tok.type = TOK_FN;
    else if (len == 6 && memcmp(tok.value, "return", 6) == 0) tok.type = TOK_RETURN;
    
    return tok;
  }
  
  if (isdigit(c)) {
    int start = lex->pos;
    while (isdigit(lex->src[lex->pos])) lex->pos++;
    
    tok.type = TOK_NUMBER;
    tok.num_value = atoi(&lex->src[start]);
    
    return tok;
  }
  
  lex->pos++;
  switch (c) {
    case '(': tok.type = TOK_LPAREN; break;
    case ')': tok.type = TOK_RPAREN; break;
    case '{': tok.type = TOK_LBRACE; break;
    case '}': tok.type = TOK_RBRACE; break;
    case ',': tok.type = TOK_COMMA; break;
    case ';': tok.type = TOK_SEMICOLON; break;
    case '+': tok.type = TOK_PLUS; break;
    case '.': tok.type = TOK_DOT; break;
  }
  return tok;
}

static void lexer_advance(Lexer* lex) {
  if (lex->current.value) free(lex->current.value);
  lex->current = next_token(lex);
}

char* parse_qualified_name(Lexer* lex) {
  if (lex->current.type != TOK_IDENT) return NULL;
  
  StringBuilder sb;
  sb_init(&sb);
  sb_append(&sb, lex->current.value);
  lexer_advance(lex);
  
  while (lex->current.type == TOK_DOT) {
    lexer_advance(lex);
    if (lex->current.type != TOK_IDENT) break;
    sb_append(&sb, ".");
    sb_append(&sb, lex->current.value);
    lexer_advance(lex);
  }
  
  return sb.data;
}

Lexer* lexer_create(const char* src) {
  Lexer* lex = malloc(sizeof(Lexer));
  lex->src = src;
  lex->pos = 0;
  lex->current = next_token(lex);
  return lex;
}

void lexer_free(Lexer* lex) {
  if (lex->current.value) free(lex->current.value);
  free(lex);
}

#endif
