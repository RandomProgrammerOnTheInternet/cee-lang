#ifndef PARSER_H
#define PARSER_H

#include <stdio.h>
#include <stdlib.h>
#include "ds.h"
#include "util.h"
#include "lexer.h"

typedef enum node_kind : u8 {
	node_base = 0,
	node_return,
	node_int_lit,
	node_char_lit,
	node_var,
	node_expr,
	node_statement,
	node_compound_statement,
	node_label,
	node_goto,
	node_prim_expr,
	node_post_expr,
	node_unary_expr,
	node_cast_expr,
	node_mul_expr,
	node_add_expr,
	node_relat_expr,
	node_equal_expr,
	node_assign_expr,
	node_if,
	node_if_else,
	node_while,
	node_do_while,
	node_for,
	node_decl_for,
	node_fn_call,
	node_declaration,
	node_init_declarator,
	node_param_declaration,
	node_param_list,
	node_arg_expr_list,
} node_kind;

typedef enum op_kind : u8 {
	op_add = 0,
	op_sub,
	op_mul,
	op_div,
	op_mod,
	op_equ,
	op_neq,
	op_fun,
	op_g,
	op_ge,
	op_l,
	op_le,
	op_inc,
	op_dec,
} op_kind;

typedef struct node_post_expr node_post_expr_t;
typedef struct node_unary_expr node_unary_expr_t;
typedef struct node_cast_expr node_cast_expr_t;
typedef struct node_mul_expr node_mul_expr_t;
typedef struct node_add_expr node_add_expr_t;
typedef struct node_relat_expr node_relat_expr_t;
typedef struct node_equal_expr node_equal_expr_t;
typedef struct node_assign_expr node_assign_expr_t;
typedef struct node_arg_expr_list node_arg_expr_list_t;
typedef struct node_expr node_expr_t;
typedef struct node_compound_statement node_compound_statement_t;
typedef struct node_member_declaration node_member_declaration_t;
typedef node_member_declaration_t* node_member_decl_ptr;
NEW_LIST(node_member_decl_ptr);

/* ===| TYPES |=== */

typedef enum base_type {
	type_void,
	type_char,
	type_int,
	type_struct,
	type_union,
} base_type;

typedef enum prefix_kind {
	prefix_static,
	prefix_const,
} prefix_kind;

typedef struct type_prefix {
	prefix_kind kind;
} type_prefix_t;
NEW_LIST(type_prefix_t);

typedef enum suffix_kind {
	suffix_ptr,
	suffix_array,
} suffix_kind;

typedef struct type_suffix {
	suffix_kind kind;
	bool has_assign_expr_node;
	node_assign_expr_t *assign_expr_node;
} type_suffix_t;
NEW_LIST(type_suffix_t);

typedef struct type {
	size_t size;
	size_t align;
	bool has_prefixes;
	LIST(type_prefix_t) prefixes;
	bool has_suffixes;
	LIST(type_suffix_t) suffixes;
	base_type base;
	LIST(node_member_decl_ptr) member_declaration_nodes;
} type_t;

typedef struct node_param_list node_param_list_t;
typedef struct obj {
	type_t type;
	bool is_fn;
	bool is_arg;
	node_param_list_t *params;
	token_t token;
	size_t stack_offset;
} obj_t;

typedef struct node_int_lit {
	token_t token;
} node_int_lit_t;

typedef struct node_char_lit {
	token_t token;
} node_char_lit_t;

/* ===| EXPRESSIONS |=== */

typedef struct node_prim_expr {
	node_kind kind;
	type_t type;
	union {
		node_int_lit_t *int_lit_node;
		node_char_lit_t *char_lit_node;
		node_expr_t *expr_node;
		obj_t obj;
	};
} node_prim_expr_t;

typedef struct node_post_expr {
	node_kind kind;
	type_t type;
	union {
			node_prim_expr_t *prim_expr_node;
		struct {
			op_kind op;
			node_post_expr_t *post_expr_node;
			bool has_arg_expr_list;
			node_arg_expr_list_t *arg_expr_list_node;
		};
	};
} node_post_expr_t;

typedef struct node_unary_expr {
	node_kind kind;
	type_t type;
	union {
		node_post_expr_t *post_expr_node;
		struct {
			op_kind op;
			node_unary_expr_t *unary_expr_node;
		};
	};
} node_unary_expr_t;

typedef struct node_cast_expr {
	node_kind kind;
	type_t type;
	union {
		node_unary_expr_t *unary_expr_node;
		node_cast_expr_t *cast_expr_node;
	};
} node_cast_expr_t;

typedef struct node_mul_expr {
	node_kind kind;
	type_t type;
	union {
		node_cast_expr_t *cast_expr_node;
		struct {
			op_kind op;
			node_mul_expr_t *lhs;
			node_cast_expr_t *rhs;
		};
	};
} node_mul_expr_t;

typedef struct node_add_expr {
	node_kind kind;
	type_t type;
	union {
		node_mul_expr_t *mul_expr_node;
		struct {
			op_kind op;
			node_add_expr_t *lhs;
			node_mul_expr_t *rhs;
		};
	};
} node_add_expr_t;

typedef struct node_relat_expr {
	node_kind kind;
	type_t type;
	union {
		node_add_expr_t *add_expr_node;
		struct {
			op_kind op;
			node_relat_expr_t *lhs;
			node_add_expr_t *rhs;
		};
	};
} node_relat_expr_t;

typedef struct node_equal_expr {
	node_kind kind;
	type_t type;
	union {
		node_relat_expr_t *relat_expr_node;
		struct {
			op_kind op;
			node_equal_expr_t *lhs;
			node_relat_expr_t *rhs;
		};
	};
} node_equal_expr_t;

typedef struct node_assign_expr {
	node_kind kind;
	type_t type;
	union {
		node_equal_expr_t *equal_expr_node;
		struct {
			obj_t lhs;
			node_equal_expr_t *rhs;
		};
	};
} node_assign_expr_t;

typedef node_assign_expr_t* node_assign_expr_ptr;
NEW_LIST(node_assign_expr_ptr);
typedef struct node_arg_expr_list {
	LIST(node_assign_expr_ptr) assign_expr_nodes;
} node_arg_expr_list_t;

typedef struct node_expr {
	type_t type;
	node_assign_expr_t *assign_expr_node;
} node_expr_t;

/* ===| DECLARATIONS |=== */

typedef struct node_init_declarator node_init_declarator_t;
typedef struct node_param_declaration node_param_declaration_t;
typedef node_param_declaration_t* node_param_decl_ptr;
NEW_LIST(node_param_decl_ptr);
typedef struct node_param_list node_param_list_t;

// functions and variables
typedef struct node_declaration {
	bool has_init_declarator;
	type_t type;
	size_t stack_offset;
	node_init_declarator_t *init_declarator_node;
} node_declaration_t;

typedef struct node_init_declarator {
	bool has_initializer;
	token_t token;
	node_assign_expr_t *initializer_node;
} node_init_declarator_t;

typedef struct node_member_declaration {
	type_t type;
	token_t token;
} node_member_declaration_t;

typedef struct node_param_declaration {
	type_t type;
	size_t stack_offset;
	token_t token;
} node_param_declaration_t;

typedef struct node_param_list {
	LIST(node_param_decl_ptr) params;
} node_param_list_t;

/* ===| STATEMENTS |=== */

typedef struct node_statement node_statement_t;
typedef struct node_compound_statement node_compound_statement_t;
typedef struct node_block_item node_block_item_t;
typedef node_block_item_t* node_block_item_ptr;
NEW_LIST(node_block_item_ptr);

typedef struct node_return {
	node_expr_t *expr_node;
} node_return_t;

typedef struct node_label {
	token_t token;
} node_label_t;

typedef struct node_goto {
	token_t token;
} node_goto_t;

typedef struct node_if {
	node_kind kind;
	node_expr_t *expr_node;
	node_statement_t *if_branch;
	node_statement_t *else_branch;
} node_if_t;

typedef struct node_while {
	node_kind kind;
	node_expr_t *expr_node;
	node_statement_t *body;
} node_while_t;

typedef struct node_for {
	node_kind kind;
	node_declaration_t *declaration_node;
	node_expr_t *expr1;
	node_expr_t *expr2;
	node_expr_t *expr3;
	node_statement_t *body;
} node_for_t;

typedef struct node_statement {
	node_kind kind;
	union {
		node_return_t *return_node;
		node_label_t *label_node;
		node_goto_t *goto_node;
		node_compound_statement_t *compound_statement_node;
		node_if_t *if_node;
		node_while_t *while_node;
		node_for_t *for_node;
		node_expr_t *expr_node;
	};
} node_statement_t;

typedef struct node_block_item {
	node_kind kind;
	union {
		node_statement_t *statement_node;
		node_declaration_t *declaration_node;
	};
} node_block_item_t;

typedef struct node_compound_statement {
	LIST(node_block_item_ptr) block_item_nodes;
} node_compound_statement_t;

/* ===| EXTERNAL DEFINITIONS |=== */

typedef struct node_fn_def {
	bool has_param_list;
	type_t type;
	token_t token;
	size_t stack_offset;
	node_param_list_t *params;
	node_compound_statement_t *compound_statement_node;
} node_fn_def_t;

typedef struct node_base {
	node_fn_def_t *fn_def_node;
} node_base_t;

NEW_LIST(obj_t);
typedef struct scope {
	LIST(obj_t) objs;
	obj_t fn;
} scope_t;

NEW_LIST(scope_t);
NEW_LIST(node_base_t);

extern size_t stack_size;
extern LIST(scope_t) scopes;

LIST(node_base_t) parse(LIST(token_t) tokens);
node_int_lit_t *parse_int_lit(LIST(token_t) tokens, size_t *i);
node_char_lit_t *parse_char_lit(LIST(token_t) tokens, size_t *i);
node_fn_def_t *parse_fn_def(LIST(token_t) tokens, size_t *i);
obj_t parse_var(LIST(token_t) tokens, size_t *i);
obj_t parse_fn(LIST(token_t) tokens, size_t *i);

node_expr_t *parse_expr(LIST(token_t) tokens, size_t *i);
node_prim_expr_t *parse_prim_expr(LIST(token_t) tokens, size_t *i);
node_post_expr_t *parse_post_expr(LIST(token_t) tokens, size_t *i);
node_unary_expr_t *parse_unary_expr(LIST(token_t) tokens, size_t *i);
node_cast_expr_t *parse_cast_expr(LIST(token_t) tokens, size_t *i);
node_mul_expr_t *parse_mul_expr(LIST(token_t) tokens, size_t *i);
node_add_expr_t *parse_add_expr(LIST(token_t) tokens, size_t *i);
node_relat_expr_t *parse_relat_expr(LIST(token_t) tokens, size_t *i);
node_equal_expr_t *parse_equal_expr(LIST(token_t) tokens, size_t *i);
node_assign_expr_t *parse_assign_expr(LIST(token_t) tokens, size_t *i);
node_arg_expr_list_t *parse_arg_expr_list(LIST(token_t) tokens, size_t *i);

node_declaration_t *parse_declaration(LIST(token_t) tokens, size_t *i);
node_init_declarator_t *parse_init_declarator(LIST(token_t) tokens, size_t *i);
node_param_list_t *parse_param_list(LIST(token_t) tokens, size_t *i);
node_param_declaration_t *parse_param_declaration(LIST(token_t) tokens, size_t *i);

node_label_t *parse_label(LIST(token_t) tokens, size_t *i);
node_goto_t *parse_goto(LIST(token_t) tokens, size_t *i);
node_compound_statement_t *parse_compound_statement(LIST(token_t) tokens, size_t *i);
node_block_item_t *parse_block_item(LIST(token_t) tokens, size_t *i);
node_if_t *parse_if(LIST(token_t) tokens, size_t *i);
node_while_t *parse_while(LIST(token_t) tokens, size_t *i);
node_for_t *parse_for(LIST(token_t) tokens, size_t *i);
node_return_t *parse_return(LIST(token_t) tokens, size_t *i);
node_statement_t *parse_statement(LIST(token_t) tokens, size_t *i);

bool identifier_is_var(token_t token);
bool identifier_is_fn(token_t token);
bool identifier_is_type(token_t token);
bool same_type(type_t t1, type_t t2);

#endif // PARSER_H
