#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "lexer.h"

static ASTNode* parse_expr_ast(Lexer* lex);
#define AST_LOC(lex, type) ast_alloc_loc((lex)->arena, type, (SrcLoc){(lex)->current.line, (lex)->current.col})

static inline void skip(Lexer* lex, TokenType type) {
  if (lex->current.type == type) lexer_advance(lex);
}

static ASTNode* parse_call_ast(Lexer* lex, char* name, SrcLoc loc) {
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_CALL, loc);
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

static ASTNode* parse_array_ast(Lexer* lex, SrcLoc loc) {
  skip(lex, TOK_LBRACKET);
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_ARRAY, loc);
  node_list_init(lex->arena, &node->as.array.items);
  
  while (lex->current.type != TOK_RBRACKET && lex->current.type != TOK_EOF) {
    node_list_push(lex->arena, &node->as.array.items, parse_expr_ast(lex));
    if (lex->current.type == TOK_COMMA) skip(lex, TOK_COMMA);
    else break;
  }
  skip(lex, TOK_RBRACKET);
  return node;
}

static ASTNode* parse_object_ast(Lexer* lex, SrcLoc loc) {
  skip(lex, TOK_LBRACE);
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_OBJECT, loc);
  node_list_init(lex->arena, &node->as.object.keys);
  node_list_init(lex->arena, &node->as.object.values);
  
  while (lex->current.type != TOK_RBRACE && lex->current.type != TOK_EOF) {
    ASTNode* key = NULL;
    SrcLoc key_loc = {lex->current.line, lex->current.col};
    
    if (lex->current.type == TOK_IDENT) {
      key = ast_alloc_loc(lex->arena, NODE_STRING, key_loc);
      key->as.string = arena_strdup(lex->arena, lex->current.value);
      lexer_advance(lex);
    } else if (lex->current.type == TOK_STRING) {
      key = ast_alloc_loc(lex->arena, NODE_STRING, key_loc);
      key->as.string = arena_strdup(lex->arena, lex->current.value);
      lexer_advance(lex);
    } else {
      break;
    }
    
    skip(lex, TOK_COLON);
    ASTNode* value = parse_expr_ast(lex);
    
    node_list_push(lex->arena, &node->as.object.keys, key);
    node_list_push(lex->arena, &node->as.object.values, value);
    
    if (lex->current.type == TOK_COMMA) skip(lex, TOK_COMMA);
    else break;
  }
  skip(lex, TOK_RBRACE);
  return node;
}

static ASTNode* parse_postfix_ast(Lexer* lex, ASTNode* left) {
  for (;;) {
    if (lex->current.type == TOK_LBRACKET) {
      SrcLoc loc = {lex->current.line, lex->current.col};
      skip(lex, TOK_LBRACKET);
      ASTNode* index = parse_expr_ast(lex);
      skip(lex, TOK_RBRACKET);
      
      ASTNode* node = ast_alloc_loc(lex->arena, NODE_INDEX, loc);
      node->as.index.object = left;
      node->as.index.index = index;
      left = node;
    } else if (lex->current.type == TOK_DOT) {
      SrcLoc loc = {lex->current.line, lex->current.col};
      skip(lex, TOK_DOT);
      if (lex->current.type != TOK_IDENT) break;
      
      ASTNode* node = ast_alloc_loc(lex->arena, NODE_PROPERTY, loc);
      node->as.property.object = left;
      node->as.property.name = (char*)intern_string(lex->arena, lex->current.value, strlen(lex->current.value));
      lexer_advance(lex);
      left = node;
    } else if (lex->current.type == TOK_LPAREN) {
      SrcLoc loc = {lex->current.line, lex->current.col};
      
      if (left->type == NODE_IDENT) {
        left = parse_call_ast(lex, left->as.ident, left->loc);
      } else {
        ASTNode* node = ast_alloc_loc(lex->arena, NODE_METHOD_CALL, loc);
        node->as.method_call.object = left;
        node_list_init(lex->arena, &node->as.method_call.args);
        
        skip(lex, TOK_LPAREN);
        while (lex->current.type != TOK_RPAREN && lex->current.type != TOK_EOF) {
          node_list_push(lex->arena, &node->as.method_call.args, parse_expr_ast(lex));
          skip(lex, TOK_COMMA);
        }
        skip(lex, TOK_RPAREN);
        left = node;
      }
    } else break;
  }
  return left;
}

static ASTNode* parse_template_string_ast(Lexer* lex) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  
  if (lex->current.type == TOK_TEMPLATE_FULL) {
    ASTNode* node = ast_alloc_loc(lex->arena, NODE_STRING, loc);
    node->as.string = arena_strdup(lex->arena, lex->current.value);
    lexer_advance(lex);
    return node;
  }
  
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_TEMPLATE_STRING, loc);
  node_list_init(lex->arena, &node->as.template_string.parts);
  
  ASTNode* str_part = ast_alloc_loc(lex->arena, NODE_STRING, loc);
  str_part->as.string = arena_strdup(lex->arena, lex->current.value);
  node_list_push(lex->arena, &node->as.template_string.parts, str_part);
  lexer_advance(lex);
  
  while (lex->current.type != TOK_TEMPLATE_END && lex->current.type != TOK_EOF) {
    ASTNode* expr = parse_expr_ast(lex);
    if (expr) node_list_push(lex->arena, &node->as.template_string.parts, expr);
    
    if (lex->current.type == TOK_TEMPLATE_MIDDLE) {
      SrcLoc mid_loc = {lex->current.line, lex->current.col};
      ASTNode* mid_str = ast_alloc_loc(lex->arena, NODE_STRING, mid_loc);
      mid_str->as.string = arena_strdup(lex->arena, lex->current.value);
      node_list_push(lex->arena, &node->as.template_string.parts, mid_str);
      lexer_advance(lex);
    } else if (lex->current.type == TOK_TEMPLATE_END) {
      break;
    } else {
      break;
    }
  }
  
  if (lex->current.type == TOK_TEMPLATE_END) {
    SrcLoc end_loc = {lex->current.line, lex->current.col};
    ASTNode* end_str = ast_alloc_loc(lex->arena, NODE_STRING, end_loc);
    end_str->as.string = arena_strdup(lex->arena, lex->current.value);
    node_list_push(lex->arena, &node->as.template_string.parts, end_str);
    lexer_advance(lex);
  }
  
  return node;
}

static ASTNode* parse_primary_ast(Lexer* lex) {
  static void* dispatch[] = {
    [TOK_NUMBER] = &&parse_number,
    [TOK_STRING] = &&parse_string,
    [TOK_TRUE] = &&parse_bool,
    [TOK_FALSE] = &&parse_bool,
    [TOK_IDENT] = &&parse_ident,
    [TOK_LBRACKET] = &&parse_array,
    [TOK_LBRACE] = &&parse_object,
    [TOK_TEMPLATE_START] = &&parse_template,
    [TOK_TEMPLATE_FULL] = &&parse_template
  };

  if (lex->current.type == TOK_NUMBER || lex->current.type == TOK_STRING || 
      lex->current.type == TOK_TRUE || lex->current.type == TOK_FALSE ||
      lex->current.type == TOK_IDENT || lex->current.type == TOK_LBRACKET ||
      lex->current.type == TOK_LBRACE || lex->current.type == TOK_TEMPLATE_START ||
      lex->current.type == TOK_TEMPLATE_FULL)
    goto *dispatch[lex->current.type];
  return NULL;

  parse_number: {
    SrcLoc loc = {lex->current.line, lex->current.col};
    ASTNode* node = ast_alloc_loc(lex->arena, NODE_NUMBER, loc);
    node->as.number = lex->current.num_value;
    lexer_advance(lex);
    return parse_postfix_ast(lex, node);
  }

  parse_string: {
    SrcLoc loc = {lex->current.line, lex->current.col};
    ASTNode* node = ast_alloc_loc(lex->arena, NODE_STRING, loc);
    node->as.string = arena_strdup(lex->arena, lex->current.value);
    lexer_advance(lex);
    return parse_postfix_ast(lex, node);
  }

  parse_bool: {
    SrcLoc loc = {lex->current.line, lex->current.col};
    ASTNode* node = ast_alloc_loc(lex->arena, NODE_BOOL, loc);
    node->as.boolean = lex->current.type == TOK_TRUE ? 1 : 0;
    lexer_advance(lex);
    return parse_postfix_ast(lex, node);
  }

  parse_ident: {
    SrcLoc loc = {lex->current.line, lex->current.col};
    char* name = arena_strdup(lex->arena, lex->current.value);
    lexer_advance(lex);
    ASTNode* node = ast_alloc_loc(lex->arena, NODE_IDENT, loc);
    node->as.ident = name;
    return parse_postfix_ast(lex, node);
  }
  
  parse_array: {
    SrcLoc loc = {lex->current.line, lex->current.col};
    ASTNode* node = parse_array_ast(lex, loc);
    return parse_postfix_ast(lex, node);
  }
  
  parse_object: {
    SrcLoc loc = {lex->current.line, lex->current.col};
    ASTNode* node = parse_object_ast(lex, loc);
    return parse_postfix_ast(lex, node);
  }
  
  parse_template: {
    ASTNode* node = parse_template_string_ast(lex);
    return parse_postfix_ast(lex, node);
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
    case TOK_PLUS:    return '+';
    case TOK_MINUS:   return '-';
    case TOK_STAR:    return '*';
    case TOK_SLASH:   return '/';
    case TOK_PERCENT: return '%';
    case TOK_EQEQ:    return '=';
    case TOK_LT:      return '<';
    case TOK_GT:      return '>';
    case TOK_LTEQ:    return 'l';
    case TOK_GTEQ:    return 'g';
    default: return 0;
  }
}

static ASTNode* parse_expr_ast(Lexer* lex) {
  ASTNode* left = parse_primary_ast(lex);
  
  while (IS_BINARY_OP(lex->current.type) || IS_COMPARISON_OP(lex->current.type)) {
    SrcLoc loc = {lex->current.line, lex->current.col};
    TokenType op = lex->current.type;
    lexer_advance(lex);
    ASTNode* binary = ast_alloc_loc(lex->arena, NODE_BINARY, loc);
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
  SrcLoc loc = {lex->current.line, lex->current.col};
  if (lex->current.type == TOK_LBRACE) {
    skip(lex, TOK_LBRACE);
    ASTNode* block = parse_block_ast(lex);
    skip(lex, TOK_RBRACE);
    return block;
  }

  ASTNode* block = ast_alloc_loc(lex->arena, NODE_PROGRAM, loc);
  node_list_init(lex->arena, &block->as.program);
  
  ASTNode* stmt = parse_stmt_ast(lex);
  if (stmt) node_list_push(lex->arena, &block->as.program, stmt);
  
  return block;
}

static ASTNode* parse_if_ast(Lexer* lex) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  skip(lex, TOK_IF);
  skip(lex, TOK_LPAREN);
  ASTNode* cond = parse_expr_ast(lex);
  skip(lex, TOK_RPAREN);
  ASTNode* then_block = parse_body_ast(lex);
  
  ASTNode* else_block = NULL;
  if (lex->current.type == TOK_ELSE) {
    SrcLoc else_loc = {lex->current.line, lex->current.col};
    skip(lex, TOK_ELSE);
    if (lex->current.type == TOK_IF) {
      else_block = ast_alloc_loc(lex->arena, NODE_PROGRAM, else_loc);
      node_list_init(lex->arena, &else_block->as.program);
      node_list_push(lex->arena, &else_block->as.program, parse_if_ast(lex));
    } else else_block = parse_body_ast(lex);
  }
  
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_IF, loc);
  node->as.if_stmt.cond = cond;
  node->as.if_stmt.then_block = then_block;
  node->as.if_stmt.else_block = else_block;
  return node;
}

static ASTNode* parse_while_ast(Lexer* lex) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  skip(lex, TOK_WHILE);
  skip(lex, TOK_LPAREN);
  ASTNode* cond = parse_expr_ast(lex);
  skip(lex, TOK_RPAREN);
  ASTNode* body = parse_body_ast(lex);
  
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_WHILE, loc);
  node->as.while_stmt.cond = cond;
  node->as.while_stmt.body = body;
  return node;
}

static ASTNode* parse_var_decl_ast(Lexer* lex, int is_const) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  lexer_advance(lex);
  
  char* name = arena_strdup(lex->arena, lex->current.value);
  skip(lex, TOK_IDENT);
  
  ASTNode* init = NULL;
  if (lex->current.type == TOK_EQ) {
    skip(lex, TOK_EQ);
    init = parse_expr_ast(lex);
  }
  skip(lex, TOK_SEMICOLON);
  
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_VAR_DECL, loc);
  node->as.var_decl.name = name;
  node->as.var_decl.init = init;
  node->as.var_decl.is_const = is_const;
  return node;
}

static ASTNode* parse_stmt_ast(Lexer* lex) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  
  if (lex->current.type == TOK_RETURN) {
    skip(lex, TOK_RETURN);
    ASTNode* node = ast_alloc_loc(lex->arena, NODE_RETURN, loc);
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
    ASTNode* stmt = ast_alloc_loc(lex->arena, NODE_EXPR_STMT, loc);
    stmt->as.expr_stmt = expr;
    skip(lex, TOK_SEMICOLON);
    return stmt;
  }
  
  if (lex->current.type == TOK_IDENT) {
    char* name = arena_strdup(lex->arena, lex->current.value);
    lexer_advance(lex);
    
    if (lex->current.type == TOK_LBRACKET) {
      ASTNode* obj = ast_alloc_loc(lex->arena, NODE_IDENT, loc);
      obj->as.ident = name;
      
      while (lex->current.type == TOK_LBRACKET) {
        SrcLoc idx_loc = {lex->current.line, lex->current.col};
        skip(lex, TOK_LBRACKET);
        ASTNode* index = parse_expr_ast(lex);
        skip(lex, TOK_RBRACKET);
        
        if (lex->current.type == TOK_EQ) {
          skip(lex, TOK_EQ);
          ASTNode* node = ast_alloc_loc(lex->arena, NODE_INDEX_ASSIGN, idx_loc);
          node->as.index_assign.object = obj;
          node->as.index_assign.index = index;
          node->as.index_assign.value = parse_expr_ast(lex);
          skip(lex, TOK_SEMICOLON);
          return node;
        }
        
        ASTNode* idx_node = ast_alloc_loc(lex->arena, NODE_INDEX, idx_loc);
        idx_node->as.index.object = obj;
        idx_node->as.index.index = index;
        obj = idx_node;
      }
      
      ASTNode* stmt = ast_alloc_loc(lex->arena, NODE_EXPR_STMT, loc);
      stmt->as.expr_stmt = obj;
      skip(lex, TOK_SEMICOLON);
      return stmt;
    }
    
    if (lex->current.type == TOK_EQ) {
      skip(lex, TOK_EQ);
      ASTNode* node = ast_alloc_loc(lex->arena, NODE_ASSIGN, loc);
      node->as.assign.name = name;
      node->as.assign.value = parse_expr_ast(lex);
      skip(lex, TOK_SEMICOLON);
      return node;
    }
    
    if (IS_COMPOUND_ASSIGN(lex->current.type)) {
      TokenType op = lex->current.type;
      lexer_advance(lex);
      ASTNode* node = ast_alloc_loc(lex->arena, NODE_COMPOUND_ASSIGN, loc);
      node->as.compound_assign.name = name;
      node->as.compound_assign.op = compound_op_char(op);
      node->as.compound_assign.value = parse_expr_ast(lex);
      skip(lex, TOK_SEMICOLON);
      return node;
    }
    
    if (lex->current.type == TOK_PLUSPLUS || lex->current.type == TOK_MINUSMINUS) {
      ASTNode* node = ast_alloc_loc(lex->arena, NODE_INCDEC, loc);
      node->as.incdec.name = name;
      node->as.incdec.op = lex->current.type == TOK_PLUSPLUS ? '+' : '-';
      node->as.incdec.is_prefix = 0;
      lexer_advance(lex);
      skip(lex, TOK_SEMICOLON);
      return node;
    }
    
    ASTNode* obj = ast_alloc_loc(lex->arena, NODE_IDENT, loc);
    obj->as.ident = name;
    
    while (lex->current.type == TOK_DOT) {
      SrcLoc prop_loc = {lex->current.line, lex->current.col};
      skip(lex, TOK_DOT);
      char* prop_name = arena_strdup(lex->arena, lex->current.value);
      lexer_advance(lex);
      
      if (lex->current.type == TOK_EQ) {
        skip(lex, TOK_EQ);
        ASTNode* node = ast_alloc_loc(lex->arena, NODE_PROPERTY_ASSIGN, prop_loc);
        node->as.prop_assign.object = obj;
        node->as.prop_assign.name = prop_name;
        node->as.prop_assign.value = parse_expr_ast(lex);
        skip(lex, TOK_SEMICOLON);
        return node;
      }
      
      ASTNode* prop_node = ast_alloc_loc(lex->arena, NODE_PROPERTY, prop_loc);
      prop_node->as.property.object = obj;
      prop_node->as.property.name = prop_name;
      obj = prop_node;
    }
    
    ASTNode* expr;
    if (lex->current.type == TOK_LPAREN) {
      if (obj->type == NODE_IDENT) {
        expr = parse_call_ast(lex, obj->as.ident, loc);
      } else {
        SrcLoc call_loc = {lex->current.line, lex->current.col};
        ASTNode* call = ast_alloc_loc(lex->arena, NODE_METHOD_CALL, call_loc);
        call->as.method_call.object = obj;
        node_list_init(lex->arena, &call->as.method_call.args);
        
        skip(lex, TOK_LPAREN);
        while (lex->current.type != TOK_RPAREN && lex->current.type != TOK_EOF) {
          node_list_push(lex->arena, &call->as.method_call.args, parse_expr_ast(lex));
          skip(lex, TOK_COMMA);
        }
        skip(lex, TOK_RPAREN);
        expr = call;
      }
    } else {
      expr = obj;
    }
    
    ASTNode* stmt = ast_alloc_loc(lex->arena, NODE_EXPR_STMT, loc);
    stmt->as.expr_stmt = expr;
    skip(lex, TOK_SEMICOLON);
    return stmt;
  }
  
  return NULL;
}

static ASTNode* parse_block_ast(Lexer* lex) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  ASTNode* block = ast_alloc_loc(lex->arena, NODE_PROGRAM, loc);
  node_list_init(lex->arena, &block->as.program);
  
  while (lex->current.type != TOK_RBRACE && lex->current.type != TOK_EOF && lex->current.type != TOK_ERR) {
    ASTNode* stmt = parse_stmt_ast(lex);
    if (stmt) node_list_push(lex->arena, &block->as.program, stmt);
    else break;
  }
  
  return block;
}

static ASTNode* parse_func_ast(Lexer* lex) {
  SrcLoc loc = {lex->current.line, lex->current.col};
  skip(lex, TOK_FUNC);
  
  ASTNode* node = ast_alloc_loc(lex->arena, NODE_FUNC_DEF, loc);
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
  SrcLoc loc = {lex->current.line, lex->current.col};
  ASTNode* program = ast_alloc_loc(lex->arena, NODE_PROGRAM, loc);
  node_list_init(lex->arena, &program->as.program);
  
  while (lex->current.type != TOK_EOF && lex->current.type != TOK_ERR) {
    ASTNode* node = lex->current.type == TOK_FUNC
      ? parse_func_ast(lex)
      : parse_stmt_ast(lex);
    if (node) node_list_push(lex->arena, &program->as.program, node);
    else break;
  }
  
  return program;
}

#endif
