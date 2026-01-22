#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "ast.h"

static ASTNode* parse_expr_ast(Lexer* lex);

static ASTNode* parse_call_ast(Lexer* lex, char* name) {
  ASTNode* node = ast_alloc(NODE_CALL);
  node->as.call.name = name;
  node_list_init(&node->as.call.args);
  
  lexer_advance(lex);
  
  if (lex->current.type != TOK_RPAREN) {
    node_list_push(&node->as.call.args, parse_expr_ast(lex));
    while (lex->current.type == TOK_COMMA) {
      lexer_advance(lex);
      node_list_push(&node->as.call.args, parse_expr_ast(lex));
    }
  }
  lexer_advance(lex);
  
  return node;
}

static ASTNode* parse_primary_ast(Lexer* lex) {
  if (lex->current.type == TOK_NUMBER) {
    ASTNode* node = ast_alloc(NODE_NUMBER);
    node->as.number = lex->current.num_value;
    lexer_advance(lex);
    return node;
  }
  
  if (lex->current.type == TOK_IDENT) {
    char* name = parse_qualified_name(lex);
    
    if (lex->current.type == TOK_LPAREN) {
      return parse_call_ast(lex, name);
    }
    
    ASTNode* node = ast_alloc(NODE_IDENT);
    node->as.ident = name;
    return node;
  }
  
  return NULL;
}

static ASTNode* parse_expr_ast(Lexer* lex) {
  ASTNode* left = parse_primary_ast(lex);
  
  while (lex->current.type == TOK_PLUS) {
    char op = '+';
    lexer_advance(lex);
    ASTNode* right = parse_primary_ast(lex);
    
    ASTNode* binary = ast_alloc(NODE_BINARY);
    binary->as.binary.op = op;
    binary->as.binary.left = left;
    binary->as.binary.right = right;
    left = binary;
  }
  
  return left;
}

static ASTNode* parse_stmt_ast(Lexer* lex) {
  if (lex->current.type == TOK_RETURN) {
    lexer_advance(lex);
    ASTNode* node = ast_alloc(NODE_RETURN);
    node->as.ret.expr = parse_expr_ast(lex);
    if (lex->current.type == TOK_SEMICOLON) lexer_advance(lex);
    return node;
  }
  
  if (lex->current.type == TOK_IDENT) {
    ASTNode* expr = parse_expr_ast(lex);
    if (lex->current.type == TOK_SEMICOLON) lexer_advance(lex);
    ASTNode* stmt = ast_alloc(NODE_EXPR_STMT);
    stmt->as.expr_stmt = expr;
    return stmt;
  }
  
  return NULL;
}

static ASTNode* parse_block_ast(Lexer* lex) {
  ASTNode* block = ast_alloc(NODE_PROGRAM);
  node_list_init(&block->as.program);
  
  while (lex->current.type != TOK_RBRACE && lex->current.type != TOK_EOF) {
    ASTNode* stmt = parse_stmt_ast(lex);
    if (stmt) node_list_push(&block->as.program, stmt);
  }
  
  return block;
}

static ASTNode* parse_func_ast(Lexer* lex) {
  lexer_advance(lex);
  
  ASTNode* node = ast_alloc(NODE_FUNC_DEF);
  node->as.func_def.name = strdup(lex->current.value);
  lexer_advance(lex);
  lexer_advance(lex);
  
  node->as.func_def.params = malloc(sizeof(char*) * 16);
  node->as.func_def.param_count = 0;
  
  if (lex->current.type == TOK_IDENT) {
    node->as.func_def.params[node->as.func_def.param_count++] = strdup(lex->current.value);
    lexer_advance(lex);
    while (lex->current.type == TOK_COMMA) {
      lexer_advance(lex);
      node->as.func_def.params[node->as.func_def.param_count++] = strdup(lex->current.value);
      lexer_advance(lex);
    }
  }
  
  lexer_advance(lex);
  lexer_advance(lex);
  
  node->as.func_def.body = parse_block_ast(lex);
  
  lexer_advance(lex);
  
  return node;
}

static ASTNode* parse_program_ast(Lexer* lex) {
  ASTNode* program = ast_alloc(NODE_PROGRAM);
  node_list_init(&program->as.program);
  
  while (lex->current.type != TOK_EOF) {
    if (lex->current.type == TOK_FN) {
      node_list_push(&program->as.program, parse_func_ast(lex));
    } else {
      ASTNode* stmt = parse_stmt_ast(lex);
      if (stmt) node_list_push(&program->as.program, stmt);
    }
  }
  
  return program;
}

#endif
