#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "ast.h"

static ASTNode* parse_expr_ast(Lexer* lex);

static inline void skip(Lexer* lex, TokenType type) {
  if (lex->current.type == type) lexer_advance(lex);
}

static ASTNode* parse_call_ast(Lexer* lex, char* name) {
  ASTNode* node = ast_alloc(lex->arena, NODE_CALL);
  node->as.call.name = name;
  node_list_init(lex->arena, &node->as.call.args);
  
  skip(lex, TOK_LPAREN);
  while (lex->current.type != TOK_RPAREN && lex->current.type != TOK_EOF) {
    node_list_push(lex->arena, &node->as.call.args, parse_expr_ast(lex));
    skip(lex, TOK_COMMA);
  }
  skip(lex, TOK_RPAREN);
  
  return node;
}

static ASTNode* parse_primary_ast(Lexer* lex) {
  static void* dispatch[] = {
    [TOK_NUMBER] = &&parse_number,
    [TOK_STRING] = &&parse_string,
    [TOK_IDENT] = &&parse_ident
  };

  if (lex->current.type == TOK_NUMBER || lex->current.type == TOK_STRING || lex->current.type == TOK_IDENT)
    goto *dispatch[lex->current.type];
  return NULL;

  parse_number: {
    ASTNode* node = ast_alloc(lex->arena, NODE_NUMBER);
    node->as.number = lex->current.num_value;
    lexer_advance(lex);
    return node;
  }

  parse_string: {
    ASTNode* node = ast_alloc(lex->arena, NODE_STRING);
    node->as.string = arena_strdup(lex->arena, lex->current.value);
    lexer_advance(lex);
    return node;
  }

  parse_ident: {
    char* name = parse_qualified_name(lex);
    if (lex->current.type == TOK_LPAREN)
      return parse_call_ast(lex, name);
    ASTNode* node = ast_alloc(lex->arena, NODE_IDENT);
    node->as.ident = name;
    return node;
  }
}

static ASTNode* parse_expr_ast(Lexer* lex) {
  ASTNode* left = parse_primary_ast(lex);
  
  while (lex->current.type == TOK_PLUS) {
    skip(lex, TOK_PLUS);
    ASTNode* binary = ast_alloc(lex->arena, NODE_BINARY);
    binary->as.binary.op = '+';
    binary->as.binary.left = left;
    binary->as.binary.right = parse_primary_ast(lex);
    left = binary;
  }
  
  return left;
}

static ASTNode* parse_stmt_ast(Lexer* lex) {
  if (lex->current.type == TOK_RETURN) {
    skip(lex, TOK_RETURN);
    ASTNode* node = ast_alloc(lex->arena, NODE_RETURN);
    node->as.ret.expr = parse_expr_ast(lex);
    skip(lex, TOK_SEMICOLON);
    return node;
  }
  
  if (lex->current.type == TOK_IDENT) {
    ASTNode* stmt = ast_alloc(lex->arena, NODE_EXPR_STMT);
    stmt->as.expr_stmt = parse_expr_ast(lex);
    skip(lex, TOK_SEMICOLON);
    return stmt;
  }
  
  return NULL;
}

static ASTNode* parse_block_ast(Lexer* lex) {
  ASTNode* block = ast_alloc(lex->arena, NODE_PROGRAM);
  node_list_init(lex->arena, &block->as.program);
  
  while (lex->current.type != TOK_RBRACE && lex->current.type != TOK_EOF) {
    ASTNode* stmt = parse_stmt_ast(lex);
    if (stmt) node_list_push(lex->arena, &block->as.program, stmt);
  }
  
  return block;
}

static ASTNode* parse_func_ast(Lexer* lex) {
  skip(lex, TOK_FN);
  
  ASTNode* node = ast_alloc(lex->arena, NODE_FUNC_DEF);
  node->as.func_def.name = arena_strdup(lex->arena, lex->current.value);
  skip(lex, TOK_IDENT);
  skip(lex, TOK_LPAREN);
  
  int param_cap = 4;
  node->as.func_def.params = ARENA_NEW_N(lex->arena, char*, param_cap);
  node->as.func_def.param_count = 0;
  
  while (lex->current.type == TOK_IDENT) {
    if (node->as.func_def.param_count >= param_cap) {
      int new_cap = param_cap * 2;
      node->as.func_def.params = ARENA_GROW(
        lex->arena, node->as.func_def.params, 
        node->as.func_def.param_count, new_cap, char*
      );
      param_cap = new_cap;
    }
    node->as.func_def.params[node->as.func_def.param_count++] = arena_strdup(lex->arena, lex->current.value);
    skip(lex, TOK_IDENT);
    skip(lex, TOK_COMMA);
  }
  
  skip(lex, TOK_RPAREN);
  skip(lex, TOK_LBRACE);
  node->as.func_def.body = parse_block_ast(lex);
  skip(lex, TOK_RBRACE);
  
  return node;
}

ASTNode* parse_program_ast(Lexer* lex) {
  ASTNode* program = ast_alloc(lex->arena, NODE_PROGRAM);
  node_list_init(lex->arena, &program->as.program);
  
  while (lex->current.type != TOK_EOF) {
    ASTNode* node = lex->current.type == TOK_FN
      ? parse_func_ast(lex)
      : parse_stmt_ast(lex);
    if (node) node_list_push(lex->arena, &program->as.program, node);
  }
  
  return program;
}

#endif
