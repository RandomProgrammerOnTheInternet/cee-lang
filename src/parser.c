#include "parser.h"

#define peek(tok) tokens.value[*i + 1].kind == tok

#define consume(tok) \
do { \
	if(tokens.value[*i].kind != tok) { \
		LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value); \
		exit(1); \
	} \
	++*i; \
} while(0);

size_t stack_size = 0;
LIST(scope_t) scopes;
#define curr_scope scopes.value[scopes.length - 1]
FILE *tree;
size_t tree_offset = 0;

const type_t CHAR_TYPE = (type_t) {
	.size = 1,
	.align = 1,
	.has_prefixes = false,
	.has_suffixes = false,
	.base = type_char
};

const type_t INT_TYPE = (type_t) {
	.size = 4,
	.align = 4,
	.has_prefixes = false,
	.has_suffixes = false,
	.base = type_int
};

void print_offset() {
	for(size_t i = 0; i < tree_offset; i++) {
		fprintf(tree, "    ");
	}
}

static inline void add_scope() {
	scope_t scope;
	INIT_LIST(scope.objs, curr_scope.objs.length);
	memcpy(scope.objs.value, curr_scope.objs.value, curr_scope.objs.length * sizeof(obj_t));
	LIST_APPEND(scopes, scope);
}

static inline void remove_scope() {
	LIST_ADD(scopes, -1);
}

LIST(node_base_t) parse(LIST(token_t) tokens) {
	LOG(PRN_GRN, "start");
	LIST(node_base_t) base_node;
	INIT_LIST(base_node, 0);

	INIT_LIST(scopes, 1); // scopes.value[0] is the global scope
	INIT_LIST(scopes.value[0].objs, 0);

	tree = fopen("out.ast", "w");
	fprintf(tree, "base\n");

	for(size_t i = 0; i < tokens.length; i++) {
		LOG(PRN_GRN, "loop");
		switch(tokens.value[i].kind) {
		case token_keyword_fn:
			LOG(PRN_GRN, "detected fn %s", tokens.value[i + 1].value);
			LIST_APPEND(base_node, ((node_base_t) {
				.fn_def_node = parse_fn_def(tokens, &i)
			}));
			LOG(PRN_GRN, "added fn");
			break;
		case token_op_semicolon: break;
		default:
			LOG(PRN_GRN, "default");
			break;
		}
	}
	fclose(tree);
	LOG(PRN_GRN, "end");
	return base_node;
}

node_int_lit_t *parse_int_lit(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "int_lit: %s\n", tokens.value[*i].value);
	node_int_lit_t *node = malloc(sizeof(node_int_lit_t));
	if(tokens.value[*i].kind != token_int_literal) {
		LOG(PRN_GRN, "ERROR");
	}
	*node = (node_int_lit_t) {
		.token = tokens.value[*i]
	};
	
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_char_lit_t *parse_char_lit(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "char_lit: %s\n", tokens.value[*i].value);
	
	node_char_lit_t *node = malloc(sizeof(node_char_lit_t));
	*node = (node_char_lit_t) {
		.token = tokens.value[*i]
	};

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_fn_def_t *parse_fn_def(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	stack_size = 0;
	++*i;
	type_t type;
	switch(tokens.value[*i].kind) {
	case token_keyword_char:
		type = CHAR_TYPE;
		break;
	case token_keyword_int:
		type = INT_TYPE;
		break;
	default:
		LOG(PRN_GRN, "ERROR INVALID FUNCTION TYPE: %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	fprintf(tree, "fn: %s\n", tokens.value[*i].value);
	if(identifier_is_fn(tokens.value[*i]) || identifier_is_var(tokens.value[*i])) {
		LOG(PRN_GRN, "ERROR");
		exit(1);
	}
	obj_t fn;
	fn.is_fn = true;
	fn.is_arg = false;
	fn.token = tokens.value[*i];
	fn.type = type;
	++*i;
	consume(token_op_left_paren);
	bool has_param_list;
	node_param_list_t *params;
	if(tokens.value[*i].kind == token_op_right_paren) {
		LOG(PRN_GRN, "no args");
		++*i;
		has_param_list = false;
	}
	else {
		LOG(PRN_GRN, "yes args");
		has_param_list = true;
		params = parse_param_list(tokens, i);
		fn.params = params;
		consume(token_op_right_paren);
	}
	consume(token_op_left_curly_brace);
	--*i;
	LIST_APPEND(curr_scope.objs, fn);
	node_fn_def_t *fn_def = malloc(sizeof(node_fn_def_t));
	add_scope();
	size_t stack_offset = 0;
	if(has_param_list) {
		for(size_t j = 0; j < params->params.length; j++) {
			stack_size += params->params.value[j]->type.size;
			obj_t var = (obj_t) {
				.is_fn = false,
				.is_arg = true,
				.token = params->params.value[j]->token,
				.type = params->params.value[j]->type,
				.stack_offset = params->params.value[j]->stack_offset,
			};
			LIST_APPEND(curr_scope.objs, var);
			stack_offset += var.stack_offset;
		}
	}
	node_compound_statement_t *comp = parse_compound_statement(tokens, i);
	remove_scope();
	LOG(PRN_GRN, "scopes.length = %zu", scopes.length);
	for(size_t j = 0; j < comp->block_item_nodes.length; j++) {
		if(comp->block_item_nodes.value[j]->kind == node_declaration) {
			stack_offset += comp->block_item_nodes.value[j]->declaration_node->stack_offset;
		}
	}
	*fn_def = (node_fn_def_t) {
		.has_param_list = has_param_list,
		.token = fn.token,
		.stack_offset = stack_offset,
		.compound_statement_node = comp,
		.params = params,
	};

	tree_offset--;
	LOG(PRN_GRN, "end");
	return fn_def;
}

node_param_list_t *parse_param_list(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "param_list\n");
	node_param_list_t *node = malloc(sizeof(node_param_list_t));
	INIT_LIST(node->params, 0);

	while(1) {
		LOG(PRN_GRN, "loop");
		LIST_APPEND(node->params, parse_param_declaration(tokens, i));
		if(node->params.length > 6) {
			LOG(PRN_GRN, "ERROR max arg count is 6");
			exit(1);
		}
		++*i;
		if(tokens.value[*i].kind == token_op_comma) {
			++*i;
		}
		else if(tokens.value[*i].kind == token_op_right_paren) {
			break;
		}
		else {
			LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
			exit(1);
		}
	}

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_param_declaration_t *parse_param_declaration(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "param_list\n");
	node_param_declaration_t *node = malloc(sizeof(node_param_declaration_t));

	type_t type;
	switch(tokens.value[*i].kind) {
	case token_keyword_char:
		type = CHAR_TYPE;
		break;
	case token_keyword_int:
		type = INT_TYPE;
		break;
	default:
		LOG(PRN_GRN, "ERROR INVALID TYPE: %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	if(tokens.value[*i].kind == token_op_right_paren
								|| identifier_is_var(tokens.value[*i])) {
		LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
		exit(1);
	}
	stack_size += type.size;
	*node = (node_param_declaration_t) {
		.type = type,
		.stack_offset = stack_size,
		.token = tokens.value[*i]
	};

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

obj_t parse_var(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	LOG(PRN_GRN, "curr_scope->objs.length = %zu", curr_scope.objs.length);
	if(curr_scope.objs.length == 0) {
		printf("error no objects in the scope");
		exit(1);
	}
	for(size_t j = 0; j < curr_scope.objs.length; j++) {
		LOG(PRN_GRN, "loop: %s", curr_scope.objs.value[j].token.value);
		if(!strcmp(tokens.value[*i].value, curr_scope.objs.value[j].token.value) &&
		   curr_scope.objs.value[j].is_fn == false) {
			fprintf(tree, "obj: %s %zu\n", tokens.value[*i].value, curr_scope.objs.value[j].stack_offset);
			tree_offset--;
			LOG(PRN_GRN, "end");
			return curr_scope.objs.value[j];
		}
	}
	LOG(PRN_GRN, "ERROR");
	exit(1);
}

obj_t parse_fn(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	LOG(PRN_GRN, "curr_scope->objs.length = %zu", curr_scope.objs.length);
	if(curr_scope.objs.length == 0) {
		printf("error no objects in the scope");
		exit(1);
	}
	for(size_t j = 0; j < curr_scope.objs.length; j++) {
		LOG(PRN_GRN, "loop: %s", curr_scope.objs.value[j].token.value);
		if(!strcmp(tokens.value[*i].value, curr_scope.objs.value[j].token.value) &&
		   curr_scope.objs.value[j].is_fn == true) {
			fprintf(tree, "obj: %s %zu\n", tokens.value[*i].value, curr_scope.objs.value[j].stack_offset);
			tree_offset--;
			LOG(PRN_GRN, "end");
			return curr_scope.objs.value[j];
		}
	}
	LOG(PRN_GRN, "ERROR");
	exit(1);
}

node_expr_t *parse_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "expr\n");
	node_expr_t *node = malloc(sizeof(node_expr_t));
	node->assign_expr_node = parse_assign_expr(tokens, i);
	node->type = node->assign_expr_node->type;

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_prim_expr_t *parse_prim_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "prim_expr\n");
	node_prim_expr_t *node = malloc(sizeof(node_prim_expr_t));
	switch(tokens.value[*i].kind) {
	case token_int_literal:
		LOG(PRN_GRN, "int lit");
		*node = (node_prim_expr_t) {
			.kind = node_int_lit,
			.type = INT_TYPE,
			.int_lit_node = parse_int_lit(tokens, i)
		};
		break;
	case token_char_literal:
		LOG(PRN_GRN, "char lit");
		*node = (node_prim_expr_t) {
			.kind = node_char_lit,
			.type = CHAR_TYPE,
			.char_lit_node = parse_char_lit(tokens, i)
		};
		break;
	case token_identifier:
		if(identifier_is_var(tokens.value[*i])) {
			*node = (node_prim_expr_t) {
				.kind = node_var,
				.obj = parse_var(tokens, i)
			};
			node->type = node->obj.type;
		}
		else if(identifier_is_fn(tokens.value[*i])) {
			*node = (node_prim_expr_t) {
				.kind = node_fn_call,
				.obj = parse_fn(tokens, i)
			};
			node->type = node->obj.type;
		}
		else {
			LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
			exit(1);
		}
		break;
	case token_op_left_paren:
		LOG(PRN_RED, "expr");
		++*i;
		*node = (node_prim_expr_t) {
			.kind = node_expr,
			.expr_node = parse_expr(tokens, i)
		};
		++*i;
		consume(token_op_right_paren);
		node->type = node->expr_node->type;
		--*i;
		break;
	default:
		for(size_t j = *i - 5; j <= *i + 5; j++) {
			LOG(PRN_GRN, "%s", tokens.value[j].value);
		}
		LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
		exit(1);
	}
	LOG(PRN_GRN, "%s", tokens.value[*i].value);
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_post_expr_t *parse_post_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "post_expr\n");
	node_post_expr_t *node = malloc(sizeof(node_post_expr_t));
	*node = (node_post_expr_t) {
		.kind = node_prim_expr,
		.prim_expr_node = parse_prim_expr(tokens, i)
	};
	node->type = node->prim_expr_node->type;
	while(1) {
		++*i;
		LOG(PRN_GRN, "loop: %s", tokens.value[*i - 1].value);
		LOG(PRN_GRN, "loop: %s", tokens.value[*i].value);
		LOG(PRN_GRN, "loop: %s", tokens.value[*i + 1].value);
		if(tokens.value[*i].kind == token_op_left_paren) {
			LOG(PRN_GRN, "tokens.value[*i].kind == token_op_left_paren");
			++*i;
			node_post_expr_t *tmp = malloc(sizeof(node_post_expr_t));
			memcpy(tmp, node, sizeof(node_post_expr_t));
			*node = (node_post_expr_t) {
				.kind = node_post_expr,
				.op = op_fun,
				.post_expr_node = tmp
			};
			if(tokens.value[*i].kind == token_op_right_paren) {
				node->has_arg_expr_list = false;
			}
			else {
				node->has_arg_expr_list = true;
				node->arg_expr_list_node = parse_arg_expr_list(tokens, i);
			}
			node->type = node->post_expr_node->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_plus_plus) {
			LOG(PRN_GRN, "tokens.value[*i].kind == token_op_plus_plus");
			++*i;
			node_post_expr_t *tmp = malloc(sizeof(node_post_expr_t));
			memcpy(tmp, node, sizeof(node_post_expr_t));
			*node = (node_post_expr_t) {
				.kind = node_post_expr,
				.op = op_inc,
				.post_expr_node = tmp
			};
			node->type = node->post_expr_node->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_minus_minus) {
			LOG(PRN_GRN, "tokens.value[*i].kind == token_op_minus_minus");
			++*i;
			node_post_expr_t *tmp = malloc(sizeof(node_post_expr_t));
			memcpy(tmp, node, sizeof(node_post_expr_t));
			*node = (node_post_expr_t) {
				.kind = node_post_expr,
				.op = op_dec,
				.post_expr_node = tmp
			};
			node->type = node->post_expr_node->type;
			continue;
		}
		--*i;
		tree_offset--;
		LOG(PRN_GRN, "end");
		return node;
	}
}

node_unary_expr_t *parse_unary_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "unary_expr\n");
	node_unary_expr_t *node = malloc(sizeof(node_unary_expr_t));
	// TODO: add switch here
	*node = (node_unary_expr_t) {
		.kind = node_post_expr,
		.post_expr_node = parse_post_expr(tokens, i)
	};
	node->type = node->post_expr_node->type;
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_cast_expr_t *parse_cast_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "cast_expr\n");
	node_cast_expr_t *node = malloc(sizeof(node_cast_expr_t));
	if(tokens.value[*i].kind != token_op_left_paren) {
		LOG(PRN_GRN, "node.kind != cast_expr");
		*node = (node_cast_expr_t) {
			.kind = node_unary_expr,
			.unary_expr_node = parse_unary_expr(tokens, i)
		};
		node->type = node->unary_expr_node->type;
		tree_offset--;
		LOG(PRN_GRN, "end");
		return node;
	}
	if(!identifier_is_type(tokens.value[*i + 1])) {
		LOG(PRN_GRN, "node.kind != cast_expr");
		*node = (node_cast_expr_t) {
			.kind = node_unary_expr,
			.unary_expr_node = parse_unary_expr(tokens, i)
		};
		node->type = node->unary_expr_node->type;
		tree_offset--;
		LOG(PRN_GRN, "end");
		return node;
	}
	++*i;
	LOG(PRN_GRN, "node.kind == cast_expr");
	type_t type;
	switch(tokens.value[*i].kind) {
	case token_keyword_char:
		type = CHAR_TYPE;
		break;
	case token_keyword_int:
		type = INT_TYPE;
		break;
	default:
		LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
	}
	++*i;
	consume(token_op_right_paren);
	*node = (node_cast_expr_t) {
		.kind = node_cast_expr,
		.type = type,
		.cast_expr_node = parse_cast_expr(tokens, i)
	};
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_mul_expr_t *parse_mul_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "mul_expr\n");
	node_mul_expr_t *node = malloc(sizeof(node_mul_expr_t));
	*node = (node_mul_expr_t) {
		.kind = node_cast_expr,
		.cast_expr_node = parse_cast_expr(tokens, i) 
	};
	node->type = node->cast_expr_node->type;

	while(1) {
		++*i;
		if(tokens.value[*i].kind == token_op_asterisk) {
			++*i;
			node_mul_expr_t *tmp = malloc(sizeof(node_mul_expr_t));
			memcpy(tmp, node, sizeof(node_mul_expr_t));
			*node = (node_mul_expr_t) {
				.kind = node_mul_expr,
				.op = op_mul,
				.lhs = tmp,
				.rhs = parse_cast_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_slash) {
			++*i;
			node_mul_expr_t *tmp = malloc(sizeof(node_mul_expr_t));
			memcpy(tmp, node, sizeof(node_mul_expr_t));
			*node = (node_mul_expr_t) {
				.kind = node_mul_expr,
				.op = op_div,
				.lhs = tmp,
				.rhs = parse_cast_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_percent) {
			++*i;
			node_mul_expr_t *tmp = malloc(sizeof(node_mul_expr_t));
			memcpy(tmp, node, sizeof(node_mul_expr_t));
			*node = (node_mul_expr_t) {
				.kind = node_mul_expr,
				.op = op_mod,
				.lhs = tmp,
				.rhs = parse_cast_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		--*i;
		tree_offset--;
		LOG(PRN_GRN, "end");
		return node;
	}
}

node_add_expr_t *parse_add_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "add_expr\n");
	node_add_expr_t *node = malloc(sizeof(node_add_expr_t));
	*node = (node_add_expr_t) {
		.kind = node_mul_expr,
		.mul_expr_node = parse_mul_expr(tokens, i)
	};
	node->type = node->mul_expr_node->type;
	while(1) {
		++*i;
		if(tokens.value[*i].kind == token_op_plus) {
			++*i;
			node_add_expr_t *tmp = malloc(sizeof(node_add_expr_t));
			memcpy(tmp, node, sizeof(node_add_expr_t));
			*node = (node_add_expr_t) {
				.kind = node_add_expr,
				.op = op_add,
				.lhs = tmp,
				.rhs = parse_mul_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_minus) {
			++*i;
			node_add_expr_t *tmp = malloc(sizeof(node_add_expr_t));
			memcpy(tmp, node, sizeof(node_add_expr_t));
			*node = (node_add_expr_t) {
				.kind = node_add_expr,
				.op = op_sub,
				.lhs = tmp,
				.rhs = parse_mul_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}

		tree_offset--;
		--*i;
		LOG(PRN_GRN, "end");
		return node;
	}
}

node_relat_expr_t *parse_relat_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "relat_expr\n");
	node_relat_expr_t *node = malloc(sizeof(node_relat_expr_t));
	*node = (node_relat_expr_t) {
		.kind = node_add_expr,
		.add_expr_node = parse_add_expr(tokens, i)
	};
	node->type = node->add_expr_node->type;
	while(1) {
		++*i;
		if(tokens.value[*i].kind == token_op_greater_than) {
			++*i;
			node_relat_expr_t *tmp = malloc(sizeof(node_relat_expr_t));
			memcpy(tmp, node, sizeof(node_relat_expr_t));
			*node = (node_relat_expr_t) {
				.kind = node_relat_expr,
				.op = op_g,
				.lhs = tmp,
				.rhs = parse_add_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_greater_than_equal_to) {
			++*i;
			node_relat_expr_t *tmp = malloc(sizeof(node_relat_expr_t));
			memcpy(tmp, node, sizeof(node_relat_expr_t));
			*node = (node_relat_expr_t) {
				.kind = node_relat_expr,
				.op = op_ge,
				.lhs = tmp,
				.rhs = parse_add_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_less_than) {
			++*i;
			node_relat_expr_t *tmp = malloc(sizeof(node_relat_expr_t));
			memcpy(tmp, node, sizeof(node_relat_expr_t));
			*node = (node_relat_expr_t) {
				.kind = node_relat_expr,
				.op = op_l,
				.lhs = tmp,
				.rhs = parse_add_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_less_than_equal_to) {
			++*i;
			node_relat_expr_t *tmp = malloc(sizeof(node_relat_expr_t));
			memcpy(tmp, node, sizeof(node_relat_expr_t));
			*node = (node_relat_expr_t) {
				.kind = node_relat_expr,
				.op = op_le,
				.lhs = tmp,
				.rhs = parse_add_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		tree_offset--;
		--*i;
		LOG(PRN_GRN, "end");
		return node;
	}
}

node_equal_expr_t *parse_equal_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "equal_expr\n");
	node_equal_expr_t *node = malloc(sizeof(node_equal_expr_t));
	*node = (node_equal_expr_t) {
		.kind = node_relat_expr,
		.relat_expr_node = parse_relat_expr(tokens, i)
	};
	node->type = node->relat_expr_node->type;
	while(1) {
		++*i;
		if(tokens.value[*i].kind == token_op_equals_equals) {
			++*i;
			node_equal_expr_t *tmp = malloc(sizeof(node_equal_expr_t));
			memcpy(tmp, node, sizeof(node_equal_expr_t));
			*node = (node_equal_expr_t) {
				.kind = node_equal_expr,
				.op = op_equ,
				.lhs = tmp,
				.rhs = parse_relat_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		else if(tokens.value[*i].kind == token_op_not_equals) {
			++*i;
			node_equal_expr_t *tmp = malloc(sizeof(node_equal_expr_t));
			memcpy(tmp, node, sizeof(node_equal_expr_t));
			*node = (node_equal_expr_t) {
				.kind = node_equal_expr,
				.op = op_neq,
				.lhs = tmp,
				.rhs = parse_relat_expr(tokens, i)
			};
			if(!same_type(node->lhs->type, node->rhs->type)) {
				LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
				exit(1);
			}
			node->type = node->lhs->type;
			continue;
		}
		tree_offset--;
		--*i;
		LOG(PRN_GRN, "end");
		return node;
	}
}

node_assign_expr_t *parse_assign_expr(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "assign_expr\n");
	node_assign_expr_t *node = malloc(sizeof(node_assign_expr_t));
	if(tokens.value[*i + 1].kind != token_op_equals) {
		node->kind = node_equal_expr;
		node->equal_expr_node = parse_equal_expr(tokens, i);
		node->type = node->equal_expr_node->type;
		goto end;
	}
	node->kind = node_assign_expr;
	node->lhs = parse_var(tokens, i);
	LOG(PRN_GRN, "set lhs");
	++*i;
	if(tokens.value[*i].kind != token_op_equals) {
		LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	node->rhs = parse_equal_expr(tokens, i);
	LOG(PRN_GRN, "rhs set");
	if(!same_type(node->lhs.type, node->rhs->type)) {
		LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
		exit(1);
	}
	node->type = node->lhs.type;
	++*i;

end:
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_arg_expr_list_t *parse_arg_expr_list(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "arg_expr_list\n");
	node_arg_expr_list_t *node = malloc(sizeof(node_arg_expr_list_t));
	INIT_LIST(node->assign_expr_nodes, 0);

	while(1) {
		LOG(PRN_GRN, "loop");
		LIST_APPEND(node->assign_expr_nodes, parse_assign_expr(tokens, i));
		if(node->assign_expr_nodes.length > 6) {
			LOG(PRN_GRN, "ERROR max arg count is 6");
			exit(1);
		}
		++*i;
		if(tokens.value[*i].kind == token_op_comma) {
			++*i;
		}
		else if(tokens.value[*i].kind == token_op_right_paren) {
			break;
		}
		else {
			LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
			exit(1);
		}
	}
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_label_t *parse_label(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "label: %s\n", tokens.value[*i].value);
	++*i;
	node_label_t *node = malloc(sizeof(node_label_t));
	*node = (node_label_t) {
		.token = tokens.value[*i - 1]
	};

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_goto_t *parse_goto(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "goto: %s\n", tokens.value[*i + 1].value);
	++*i;
	if(tokens.value[*i].kind != token_identifier) {
		LOG(PRN_GRN, "ERROR");
		exit(1);
	}
	++*i;
	if(tokens.value[*i].kind != token_op_semicolon) {
		LOG(PRN_GRN, "ERROR");
		exit(1);
	}
	node_goto_t *node = malloc(sizeof(node_goto_t));
	*node = (node_goto_t) {
		.token = tokens.value[*i - 1]
	};

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_compound_statement_t *parse_compound_statement(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "compound_statement\n");
	node_compound_statement_t *node = malloc(sizeof(node_compound_statement_t));
	INIT_LIST(node->block_item_nodes, 0);

	LOG(PRN_GRN, "%s", tokens.value[*i].value);
	++*i;
	while(tokens.value[*i].kind != token_op_right_curly_brace) {
		LOG(PRN_GRN, "loop %s", tokens.value[*i].value);
		LIST_APPEND(node->block_item_nodes, parse_block_item(tokens, i));
		++*i;
	}
	LOG(PRN_GRN, "loop end");

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_block_item_t *parse_block_item(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "block_item\n");

	node_block_item_t *node = malloc(sizeof(node_block_item_t));
	LOG(PRN_GRN, "%s", tokens.value[*i].value);
	switch(tokens.value[*i].kind) {
	case token_keyword_char:
	case token_keyword_int:
		*node = (node_block_item_t) {
			.kind = node_declaration,
			.declaration_node = parse_declaration(tokens, i)
		};
		break;
	default:
		*node = (node_block_item_t) {
			.kind = node_statement,
			.statement_node = parse_statement(tokens, i)
		};
		break;
	}
	
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_if_t *parse_if(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "if\n");
	node_if_t *node = malloc(sizeof(node_if_t));
	++*i;
	if(tokens.value[*i].kind != token_op_left_paren) {
		LOG(PRN_GRN, "ERROR");
		exit(1);
	}
	++*i;
	node->expr_node = parse_expr(tokens, i);
	++*i;
	if(tokens.value[*i].kind != token_op_right_paren) {
		LOG(PRN_GRN, "ERROR");
		exit(1);
	}
	++*i;
	node->if_branch = parse_statement(tokens, i);
	++*i;
	if(tokens.value[*i].kind == token_keyword_else) {
		++*i;
		LOG(PRN_GRN, "detected else");
		node->kind = node_if_else;
		node->else_branch = parse_statement(tokens, i);
		goto end;
	}
	--*i;
	LOG(PRN_GRN, "no else");
	node->kind = node_if;
	
end:
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_while_t *parse_while(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	node_while_t *node = malloc(sizeof(node_while_t));
	if(tokens.value[*i].kind == token_keyword_while) {
		LOG(PRN_GRN, "while");
		fprintf(tree, "while\n");
		node->kind = node_while;
		++*i;
		if(tokens.value[*i].kind != token_op_left_paren) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
		++*i;
		node->expr_node = parse_expr(tokens, i);
		++*i;
		if(tokens.value[*i].kind != token_op_right_paren) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
		++*i;
		node->body = parse_statement(tokens, i);
	}
	else {
		LOG(PRN_GRN, "do_while");
		fprintf(tree, "do_while\n");
		node->kind = node_do_while;
		++*i;
		node->body = parse_statement(tokens, i);
		++*i;
		if(tokens.value[*i].kind != token_keyword_while) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
		++*i;
		if(tokens.value[*i].kind != token_op_left_paren) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
		++*i;
		node->expr_node = parse_expr(tokens, i);
		++*i;
		if(tokens.value[*i].kind != token_op_right_paren) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
		++*i;
		if(tokens.value[*i].kind != token_op_semicolon) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
	}
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_for_t *parse_for(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "for\n");
	node_for_t *node = malloc(sizeof(node_for_t));
	++*i;
	if(tokens.value[*i].kind != token_op_left_paren) {
		LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	if(tokens.value[*i].kind == token_keyword_int) {
		node->kind = node_decl_for;
		node->declaration_node = parse_declaration(tokens, i);
	}
	else {
		node->kind = node_for;
		node->expr1 = parse_expr(tokens, i);
		++*i;
		if(tokens.value[*i].kind != token_op_semicolon) {
			LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
			exit(1);
		}
	}
	++*i;
	node->expr2 = parse_expr(tokens, i);
	++*i;
	if(tokens.value[*i].kind != token_op_semicolon) {
		LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	node->expr3 = parse_expr(tokens, i);
	if(tokens.value[*i].kind != token_op_right_paren) {
		LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	node->body = parse_statement(tokens, i);

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_return_t *parse_return(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "return\n");
	++*i;
	node_return_t *node = malloc(sizeof(node_return_t));
	*node = (node_return_t) {
		.expr_node = parse_expr(tokens, i)
	};
	if(!same_type(node->expr_node->type, scopes.value[0].objs.value[scopes.value[0].objs.length - 1].type)) {
		LOG(PRN_GRN, "ERROR DIFFERENT TYPES");
		exit(1);
	}
	++*i;
	if(tokens.value[*i].kind != token_op_semicolon) {
		LOG(PRN_GRN, "ERROR");
	}

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_statement_t *parse_statement(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "statement\n");
	node_statement_t *node = malloc(sizeof(node_statement_t));
	switch(tokens.value[*i].kind) {
	case token_keyword_return:
		LOG(PRN_GRN, "detected keyword return");
		*node = (node_statement_t) {
			.kind = node_return,
			.return_node = parse_return(tokens, i)
		};
		tree_offset--;
		LOG(PRN_GRN, "end return");
		return node;
	case token_keyword_goto:
		LOG(PRN_GRN, "detected keyword goto");
		*node = (node_statement_t) {
			.kind = node_goto,
			.goto_node = parse_goto(tokens, i)
		};
		tree_offset--;
		LOG(PRN_GRN, "end goto");
		return node;
	case token_op_left_curly_brace:
		LOG(PRN_GRN, "detected op_left_curly_brace");
		add_scope();
		*node = (node_statement_t) {
			.kind = node_compound_statement,
			.compound_statement_node = parse_compound_statement(tokens, i)
		};
		remove_scope();
		tree_offset--;
		LOG(PRN_GRN, "end left curly");
		return node;
	case token_keyword_if:
		LOG(PRN_GRN, "detected keyword if");
		*node = (node_statement_t) {
			.kind = node_if,
			.if_node = parse_if(tokens, i)
		};
		tree_offset--;
		LOG(PRN_GRN, "end if");
		return node;
	case token_keyword_while:
		LOG(PRN_GRN, "detected keyword while");
		*node = (node_statement_t) {
			.kind = node_while,
			.while_node = parse_while(tokens, i)
		};
		tree_offset--;
		LOG(PRN_GRN, "end while");
		return node;
	case token_keyword_do:
		LOG(PRN_GRN, "detected keyword do");
		*node = (node_statement_t) {
			.kind = node_while,
			.while_node = parse_while(tokens, i)
		};
		tree_offset--;
		LOG(PRN_GRN, "end do");
		return node;
	case token_keyword_for:
		LOG(PRN_GRN, "detected keyword for");
		*node = (node_statement_t) {
			.kind = node_for,
			.for_node = parse_for(tokens, i)
		};
		tree_offset--;
		LOG(PRN_GRN, "end for");
		return node;
	case token_identifier:
		LOG(PRN_GRN, "token_identifier: %s", tokens.value[*i].value);
		if(identifier_is_var(tokens.value[*i])) {
			LOG(PRN_GRN, "identifier is var");
			*node = (node_statement_t) {
				.kind = node_expr,
				.expr_node = parse_expr(tokens, i)
			};
			tree_offset--;
			return node;
		}
		else if(identifier_is_fn(tokens.value[*i])) {
			LOG(PRN_GRN, "identifier is fn");
			*node = (node_statement_t) {
				.kind = node_expr,
				.expr_node = parse_expr(tokens, i)
			};
			tree_offset--;
			return node;
		}
		else if(tokens.value[*i + 1].kind == token_op_colon) {
			LOG(PRN_GRN, "identifier is label");
			*node = (node_statement_t) {
				.kind = node_label,
				.label_node = parse_label(tokens, i)
			};
			tree_offset--;
			return node;
		}
		else {
			LOG(PRN_GRN, "ERROR");
			exit(1);
		}
	default:
		LOG(PRN_GRN, "ERROR %s", tokens.value[*i].value);
		exit(1);
	}
	printf("impossible error parse_statement\n");
	exit(1);
}

node_declaration_t *parse_declaration(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "declaration\n");

	node_declaration_t *node = malloc(sizeof(node_declaration_t));
	type_t type;
	switch(tokens.value[*i].kind) {
	case token_keyword_char:
		type = CHAR_TYPE;
		break;
	case token_keyword_int:
		type = INT_TYPE;
		break;
	default:
		LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
		exit(1);
	}
	++*i;
	LOG(PRN_GRN, "%s", tokens.value[*i].value);
	if(tokens.value[*i].kind != token_identifier) {
		LOG(PRN_GRN, "tokens.value[*i].kind != token_identifier");
		*node = (node_declaration_t) {
			.has_init_declarator = false,
			.type = type
		};
	}
	else {
		LOG(PRN_GRN, "tokens.value[*i].kind == token_identifier");
		stack_size += type.size;
		*node = (node_declaration_t) {
			.has_init_declarator = true,
			.stack_offset = stack_size,
			.init_declarator_node = parse_init_declarator(tokens, i),
			.type = type
		};
		obj_t var = (obj_t) {
			.is_fn = false,
			.stack_offset = stack_size,
			.is_arg = false,
			.token = node->init_declarator_node->token,
			.type = type
		};
		if(node->init_declarator_node->has_initializer
			&& !same_type(type, node->init_declarator_node->initializer_node->type)) {
			LOG(PRN_GRN, "ERROR DIFFERENT TYPES: %zu %zu", type.size,
			node->init_declarator_node->initializer_node->type.size);
			exit(1);
		}
		LOG(PRN_GRN, "%s", var.token.value);
		LOG(PRN_GRN, "%zu", var.stack_offset);
		LOG(PRN_GRN, "%zu", var.type.size);
		LIST_APPEND(curr_scope.objs, var);
	}
	if(tokens.value[*i].kind != token_op_semicolon) {
		LOG(PRN_GRN, "ERROR: %s", tokens.value[*i].value);
		exit(1);
	}

	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

node_init_declarator_t *parse_init_declarator(LIST(token_t) tokens, size_t *i) {
	LOG(PRN_GRN, "start");
	tree_offset++;
	print_offset();
	fprintf(tree, "init_declarator\n");

	node_init_declarator_t *node = malloc(sizeof(node_init_declarator_t));
	consume(token_identifier);
	if(tokens.value[*i].kind != token_op_equals) {
		*node = (node_init_declarator_t) {
			.has_initializer = false,
			.token = tokens.value[*i - 1]
		};
	}
	else {
		++*i;
		*node = (node_init_declarator_t) {
			.has_initializer = true,
			.token = tokens.value[*i - 2],
			.initializer_node = parse_assign_expr(tokens, i)
		};
		++*i;
	}
	
	tree_offset--;
	LOG(PRN_GRN, "end");
	return node;
}

bool identifier_is_var(token_t token) {
	LOG(PRN_GRN, "start");
	for(size_t i = 0; i < curr_scope.objs.length; i++) {
		LOG(PRN_GRN, "loop: %s", curr_scope.objs.value[i].token.value);
		if(!strcmp(token.value, curr_scope.objs.value[i].token.value) &&
		   curr_scope.objs.value[i].is_fn == false) {
			LOG(PRN_GRN, "identifier %s is var", token.value);
			LOG(PRN_GRN, "end");
			return true;
		}
	}
	LOG(PRN_GRN, "identifier %s is not var", token.value);
	LOG(PRN_GRN, "end");
	return false;
}

bool identifier_is_fn(token_t token) {
	LOG(PRN_GRN, "start");
	for(size_t i = 0; i < curr_scope.objs.length; i++) {
		if(!strcmp(token.value, curr_scope.objs.value[i].token.value) &&
		   curr_scope.objs.value[i].is_fn == true) {
			LOG(PRN_GRN, "identifier %s is fn", token.value);
			LOG(PRN_GRN, "end");
			return true;
		}
	}
	LOG(PRN_GRN, "identifier %s is not fn", token.value);
	LOG(PRN_GRN, "end");
	return false;
}

bool identifier_is_type(token_t token) {
	LOG(PRN_GRN, "start");
	switch(token.kind) {
	case token_keyword_char: [[fallthrough]];
	case token_keyword_int:
		return true;
	}
	return false;
}

bool same_type(type_t t1, type_t t2) {
	if(t1.size != t2.size || t1.align != t2.align
		|| t1.has_prefixes != t2.has_prefixes
		|| t1.has_suffixes != t2.has_suffixes
		|| t1.base != t2.base) {
		return false;
	}
	if(!t1.has_prefixes) {
		goto check_suffixes;
	}
	LOG(PRN_GRN, "ERROR PREFIXES NOT IMPLEMENTED");
	exit(1);
check_suffixes:
	if(!t1.has_suffixes) {
		goto check_members;
	}
	LOG(PRN_GRN, "ERROR SUFFIXES NOT IMPLEMENTED");
	exit(1);
check_members:
	if(t1.base != type_struct && t1.base != type_union) {
		goto end;
	}
	LOG(PRN_GRN, "ERROR STRUCTS/UNIONS NOT IMPLEMENTED");
	exit(1);
	
end:
	return true;
}
