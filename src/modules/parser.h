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

static char compound_op_char(TokenType t) {
  switch (t) {
    case TOK_PLUSEQ:  return '+';
    case TOK_MINUSEQ: return '-';
    case TOK_STAREQ:  return '*';
    case TOK_SLASHEQ: return '/';
    default: return 0;
  }
}

static char op_char(TokenType t) {
  switch (t) {
    case TOK_PLUS:  return '+';
    case TOK_MINUS: return '-';
    case TOK_STAR:  return '*';
    case TOK_SLASH: return '/';
    case TOK_EQEQ:  return '=';
    case TOK_LT:    return '<';
    case TOK_GT:    return '>';
    case TOK_LTEQ:  return 'l';
    case TOK_GTEQ:  return 'g';
    default: return 0;
  }
}

static ASTNode* parse_expr_ast(Lexer* lex) {
  ASTNode* left = parse_primary_ast(lex);
  
  while (IS_BINARY_OP(lex->current.type) || IS_COMPARISON_OP(lex->current.type)) {
    TokenType op = lex->current.type;
    lexer_advance(lex);
    ASTNode* binary = ast_alloc(lex->arena, NODE_BINARY);
    binary->as.binary.op = op_char(op);
    binary->as.binary.left = left;
    binary->as.binary.right = parse_primary_ast(lex);
    left = binary;
  }
  
  return left;
}

static ASTNode* parse_stmt_ast(Lexer* lex);
static ASTNode* parse_block_ast(Lexer* lex);

static ASTNode* parse_body_ast(Lexer* lex) {
  if (lex->current.type == TOK_LBRACE) {
    skip(lex, TOK_LBRACE);
    ASTNode* block = parse_block_ast(lex);
    skip(lex, TOK_RBRACE);
    return block;
  }

  ASTNode* block = ast_alloc(lex->arena, NODE_PROGRAM);
  node_list_init(lex->arena, &block->as.program);
  
  ASTNode* stmt = parse_stmt_ast(lex);
  if (stmt) node_list_push(lex->arena, &block->as.program, stmt);
  
  return block;
}

static ASTNode* parse_if_ast(Lexer* lex) {
  skip(lex, TOK_IF);
  skip(lex, TOK_LPAREN);
  ASTNode* cond = parse_expr_ast(lex);
  skip(lex, TOK_RPAREN);
  ASTNode* then_block = parse_body_ast(lex);
  
  ASTNode* else_block = NULL;
  if (lex->current.type == TOK_ELSE) {
    skip(lex, TOK_ELSE);
    if (lex->current.type == TOK_IF) {
      else_block = ast_alloc(lex->arena, NODE_PROGRAM);
      node_list_init(lex->arena, &else_block->as.program);
      node_list_push(lex->arena, &else_block->as.program, parse_if_ast(lex));
    } else else_block = parse_body_ast(lex);
  }
  
  ASTNode* node = ast_alloc(lex->arena, NODE_IF);
  node->as.if_stmt.cond = cond;
  node->as.if_stmt.then_block = then_block;
  node->as.if_stmt.else_block = else_block;
  return node;
}

static ASTNode* parse_while_ast(Lexer* lex) {
  skip(lex, TOK_WHILE);
  skip(lex, TOK_LPAREN);
  ASTNode* cond = parse_expr_ast(lex);
  skip(lex, TOK_RPAREN);
  ASTNode* body = parse_body_ast(lex);
  
  ASTNode* node = ast_alloc(lex->arena, NODE_WHILE);
  node->as.while_stmt.cond = cond;
  node->as.while_stmt.body = body;
  return node;
}

static ASTNode* parse_var_decl_ast(Lexer* lex, int is_const) {
  lexer_advance(lex);
  
  char* name = arena_strdup(lex->arena, lex->current.value);
  skip(lex, TOK_IDENT);
  
  ASTNode* init = NULL;
  if (lex->current.type == TOK_EQ) {
    skip(lex, TOK_EQ);
    init = parse_expr_ast(lex);
  }
  skip(lex, TOK_SEMICOLON);
  
  ASTNode* node = ast_alloc(lex->arena, NODE_VAR_DECL);
  node->as.var_decl.name = name;
  node->as.var_decl.init = init;
  node->as.var_decl.is_const = is_const;
  return node;
}

static ASTNode* parse_stmt_ast(Lexer* lex) {
  if (lex->current.type == TOK_RETURN) {
    skip(lex, TOK_RETURN);
    ASTNode* node = ast_alloc(lex->arena, NODE_RETURN);
    node->as.ret.expr = parse_expr_ast(lex);
    skip(lex, TOK_SEMICOLON);
    return node;
  }
  
  if (lex->current.type == TOK_IF) return parse_if_ast(lex);
  if (lex->current.type == TOK_WHILE) return parse_while_ast(lex);
  if (lex->current.type == TOK_LET) return parse_var_decl_ast(lex, 0);
  if (lex->current.type == TOK_CONST) return parse_var_decl_ast(lex, 1);
  
  if (lex->current.type == TOK_VOID) {
    skip(lex, TOK_VOID);
    ASTNode* expr = parse_expr_ast(lex);
    ASTNode* stmt = ast_alloc(lex->arena, NODE_EXPR_STMT);
    stmt->as.expr_stmt = expr;
    skip(lex, TOK_SEMICOLON);
    return stmt;
  }
  
  if (lex->current.type == TOK_IDENT) {
    char* name = arena_strdup(lex->arena, lex->current.value);
    lexer_advance(lex);
    
    if (lex->current.type == TOK_EQ) {
      skip(lex, TOK_EQ);
      ASTNode* node = ast_alloc(lex->arena, NODE_ASSIGN);
      node->as.assign.name = name;
      node->as.assign.value = parse_expr_ast(lex);
      skip(lex, TOK_SEMICOLON);
      return node;
    }
    
    if (IS_COMPOUND_ASSIGN(lex->current.type)) {
      TokenType op = lex->current.type;
      lexer_advance(lex);
      ASTNode* node = ast_alloc(lex->arena, NODE_COMPOUND_ASSIGN);
      node->as.compound_assign.name = name;
      node->as.compound_assign.op = compound_op_char(op);
      node->as.compound_assign.value = parse_expr_ast(lex);
      skip(lex, TOK_SEMICOLON);
      return node;
    }
    
    if (lex->current.type == TOK_PLUSPLUS || lex->current.type == TOK_MINUSMINUS) {
      ASTNode* node = ast_alloc(lex->arena, NODE_INCDEC);
      node->as.incdec.name = name;
      node->as.incdec.op = lex->current.type == TOK_PLUSPLUS ? '+' : '-';
      node->as.incdec.is_prefix = 0;
      lexer_advance(lex);
      skip(lex, TOK_SEMICOLON);
      return node;
    }
    
    ASTNode* ident = ast_alloc(lex->arena, NODE_IDENT);
    ident->as.ident = name;
    
    while (lex->current.type == TOK_DOT) {
      skip(lex, TOK_DOT);
      size_t len = strlen(name) + 1 + strlen(lex->current.value) + 1;
      char* qualified = ARENA_NEW_N(lex->arena, char, len);
      snprintf(qualified, len, "%s.%s", name, lex->current.value);
      name = qualified;
      ident->as.ident = name;
      lexer_advance(lex);
    }
    
    ASTNode* expr;
    if (lex->current.type == TOK_LPAREN) {
      expr = parse_call_ast(lex, name);
    } else {
      expr = ident;
    }
    
    ASTNode* stmt = ast_alloc(lex->arena, NODE_EXPR_STMT);
    stmt->as.expr_stmt = expr;
    skip(lex, TOK_SEMICOLON);
    return stmt;
  }
  
  return NULL;
}

static ASTNode* parse_block_ast(Lexer* lex) {
  ASTNode* block = ast_alloc(lex->arena, NODE_PROGRAM);
  node_list_init(lex->arena, &block->as.program);
  
  while (lex->current.type != TOK_RBRACE && lex->current.type != TOK_EOF && lex->current.type != TOK_ERR) {
    ASTNode* stmt = parse_stmt_ast(lex);
    if (stmt) node_list_push(lex->arena, &block->as.program, stmt);
    else break;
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
  
  while (lex->current.type != TOK_EOF && lex->current.type != TOK_ERR) {
    ASTNode* node = lex->current.type == TOK_FN
      ? parse_func_ast(lex)
      : parse_stmt_ast(lex);
    if (node) node_list_push(lex->arena, &program->as.program, node);
    else break;
  }
  
  return program;
}

#endif
