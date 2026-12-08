#include "codegen.h"

#define print(msg, ...) fprintf(asm_file, msg __VA_OPT__(,) __VA_ARGS__)

FILE *asm_file = NULL;

static const char *arg_reg8[] =  {"dil", "sil",  "dl",  "cl", "r8b", "r9b"};
static const char *arg_reg16[] = { "di",  "si",  "dx",  "bx", "r8w", "r9w"};
static const char *arg_reg32[] = {"edi", "esi", "edx", "ecx", "r8d", "r9d"};
static const char *arg_reg64[] = {"rdi", "rsi", "rdx", "rcx",  "r8",  "r9"};

static void generate_fn_def(node_fn_def_t node);
static void generate_statement(node_statement_t node);
static void generate_compound_statement(node_compound_statement_t node);
static void generate_block_item(node_block_item_t node);
static void generate_declaration(node_declaration_t node);
static void generate_if(node_if_t node);
static void generate_while(node_while_t node);
static void generate_for(node_for_t node);
static void generate_return(node_return_t node);
static void generate_label(node_label_t node);
static void generate_goto(node_goto_t node);
static void generate_prim_expr(node_prim_expr_t expr);
static void generate_post_expr(node_post_expr_t expr);
static void generate_mul_expr(node_mul_expr_t expr);
static void generate_add_expr(node_add_expr_t expr);
static void generate_relat_expr(node_relat_expr_t expr);
static void generate_equal_expr(node_equal_expr_t expr);
static void generate_assign_expr(node_assign_expr_t expr);
static void generate_arg_expr_list(node_arg_expr_list_t expr);
static void generate_expr(node_expr_t expr);

static inline char *var(size_t stack_offset, size_t size) {
	char *str = malloc(24); // size of string (17) + extra for number digits (7 digits)
	switch(size) {
	case 1:
		sprintf(str, "byte ptr [rbp-%zu]", stack_offset);
		break;
	case 2:
		sprintf(str, "word ptr [rbp-%zu]", stack_offset);
		break;
	case 4:
		sprintf(str, "dword ptr [rbp-%zu]", stack_offset);
		break;
	case 8:
		sprintf(str, "qword ptr [rbp-%zu]", stack_offset);
		break;
	default:
		LOG(PRN_YLW, "ERROR %zu", size);
		exit(1);
	}
	return str;
}

static inline const char *arg_reg(int arg, size_t size) {
	switch(size) {
	case 1:
		return arg_reg8[arg];
	case 2:
		return arg_reg16[arg];
	case 4:
		return arg_reg32[arg];
	case 8:
		return arg_reg64[arg];
	default:
		LOG(PRN_GRN, "ERROR: %zu", size);
		exit(1);
	}
}

static inline char *reg_a(size_t size) {
	switch(size) {
	case 1:
		return "al";
	case 2:
		return "ax";
	case 4:
		return "eax";
	case 8:
		return "rax";
	}
}

static inline char *reg_b(size_t size) {
	switch(size) {
	case 1:
		return "bl";
	case 2:
		return "bx";
	case 4:
		return "ebx";
	case 8:
		return "rbx";
	}
}

/* instructions */

static inline void push(char *s) {
	print("\tpush %s\n", s);
}

static inline void pop(char *s) {
	print("\tpop %s\n", s);
}

static inline void call(char *fn) {
	print("\tcall %s\n", fn);
}

static inline void and(char *dest, char *src) {
	print("\tand %s, %s\n", dest, src);
}

static inline void mov(char *dest, char *src) {
	print("\tmov %s, %s\n", dest, src);
}

static inline void movzx(char *dest, char *src) {
	print("\tmovzx %s, %s\n", dest, src);
}

static inline void movsx(char *dest, char *src) {
	print("\tmovsx %s, %s\n", dest, src);
}

static inline void cmp(char *lhs, char *rhs) {
	print("\tcmp %s, %s\n", lhs, rhs);
}

static inline void test(char *lhs, char *rhs) {
	print("\ttest %s, %s\n", lhs, rhs);
}

static inline void sete(char *s) {
	print("\tsete %s\n", s);
}

static inline void setne(char *s) {
	print("\tsetne %s\n", s);
}

static inline void setg(char *s) {
	print("\tsetg %s\n", s);
}

static inline void setge(char *s) {
	print("\tsetge %s\n", s);
}

static inline void setl(char *s) {
	print("\tsetl %s\n", s);
}

static inline void setle(char *s) {
	print("\tsetle %s\n", s);
}

static inline void jmp(char *s) {
	print("\tjmp %s\n", s);
}

static inline void imul(char *lhs, char *rhs) {
	print("\timul %s, %s\n", lhs, rhs);
}

static inline void idiv(char *s) {
	print("\tidiv %s\n", s);
}

static inline void add(char *lhs, char *rhs) {
	print("\tadd %s, %s\n", lhs, rhs);
}

static inline void sub(char *lhs, char *rhs) {
	print("\tsub %s, %s\n", lhs, rhs);
}

FILE *generate_asm_x86(LIST(node_base_t) node) {
	LOG(PRN_YLW, "called generate_asm(): x86 backend");
	asm_file = fopen("out.asm", "w");
	LOG(PRN_YLW, "opened file");
	print(".intel_syntax noprefix\n");
	for(size_t i = 0; i < node.length; i++) {
		LOG(PRN_YLW, "loop");
		generate_fn_def(*node.value[i].fn_def_node);
	}
//	LIST_FREE(node);
	
	return asm_file;
}

void generate_fn_def(node_fn_def_t node) {
	LOG(PRN_YLW, "start");
	print(".global %s\n", node.token.value);
	print("%s:\n", node.token.value);
	print("\tpush rbp\n");
	print("\tmov rbp, rsp\n");
	print("\tsub rsp, %zu\n", node.stack_offset);
	if(node.has_param_list) {
		for(size_t i = 0; i < node.params->params.length; i++) {
			mov(var(node.params->params.value[i]->stack_offset,
				           node.params->params.value[i]->type.size),
				           arg_reg(i, node.params->params.value[i]->type.size));
		}
	}
	generate_compound_statement(*node.compound_statement_node);

	LOG(PRN_YLW, "end");
}

void generate_statement(node_statement_t node) {
	LOG(PRN_YLW, "start");
	switch(node.kind) {
	case node_return:
		LOG(PRN_YLW, "detected node_return");
		generate_return(*node.return_node);
		break;
	case node_label:
		LOG(PRN_YLW, "detected node_label");
		generate_label(*node.label_node);
		break;
	case node_goto:
		LOG(PRN_YLW, "detected node_goto");
		generate_goto(*node.goto_node);
		break;
	case node_compound_statement:
		LOG(PRN_YLW, "detected node_compound_statement");
		generate_compound_statement(*node.compound_statement_node);
		break;
	case node_if:
		LOG(PRN_YLW, "detected node_if");
		generate_if(*node.if_node);
		break;
	case node_while:
		LOG(PRN_YLW, "detected node_while");
		generate_while(*node.while_node);
		break;
	case node_for:
		LOG(PRN_YLW, "detected node_for");
		generate_for(*node.for_node);
		break;
	case node_expr:
		LOG(PRN_YLW, "detected node_expr");
		generate_expr(*node.expr_node);
		break;
	default:
		LOG(PRN_YLW, "default");
		break;
	}
}

void generate_compound_statement(node_compound_statement_t node) {
	LOG(PRN_YLW, "start");
	LOG(PRN_YLW, "%zu", node.block_item_nodes.length);

	for(size_t i = 0; i < node.block_item_nodes.length; i++) {
		LOG(PRN_YLW, "loop");
		generate_block_item(*node.block_item_nodes.value[i]);
	}
	LOG(PRN_YLW, "end");
}

void generate_block_item(node_block_item_t node) {
	LOG(PRN_YLW, "start");

	switch(node.kind) {
	case node_declaration:
		generate_declaration(*node.declaration_node);
		break;
	case node_statement:
		generate_statement(*node.statement_node);
		break;
	}

	LOG(PRN_YLW, "end");
}

void generate_declaration(node_declaration_t node) {
	LOG(PRN_YLW, "start");

	if(!node.has_init_declarator) {
		goto end;
	}
	if(node.init_declarator_node->has_initializer) {
		generate_assign_expr(*node.init_declarator_node->initializer_node);
		mov(var(node.stack_offset, node.type.size), reg_a(node.type.size));
	}
	else {
		mov(var(node.stack_offset, node.type.size), "0");
	}

end:
	LOG(PRN_YLW, "end");
}

void generate_if(node_if_t node) {
	LOG(PRN_YLW, "start");
	static size_t num = 0;
	LOG(PRN_YLW, "num = %zu", num);

	generate_expr(*node.expr_node);
	test("eax", "eax"); // thank you therealblue24 for this tip
	print("\tje .Lif%zu\n", num);
	generate_statement(*node.if_branch);

	if(node.kind == node_if_else) {
		print("\tjmp .Lif%zu\n", num + 1);
	}

	print(".Lif%zu:\n", num);
	num++;
	if(node.kind == node_if_else) {
		generate_statement(*node.else_branch);
		print(".Lif%zu:\n", num);
		num++;
	}

	LOG(PRN_YLW, "end");
}

void generate_while(node_while_t node) {
	LOG(PRN_YLW, "start");
	static size_t num = 0;
	LOG(PRN_YLW, "num = %zu", num);
	if(node.kind == node_while) {
		print(".Lwhile%zu:\n", num);
		generate_expr(*node.expr_node);
		test("eax", "eax");
		print("\tje .Lwhile%zu\n", num + 1);
		generate_statement(*node.body);
		print("\tjmp .Lwhile%zu\n", num);
		num++;
		print(".Lwhile%zu:\n", num);
		num++;
	}
	else {
		print(".Lwhile%zu:\n", num);
		generate_statement(*node.body);
		generate_expr(*node.expr_node);
		test("eax", "eax");
		print("\tjne .Lwhile%zu\n", num);
		num++;
	}

	LOG(PRN_YLW, "end");
}

void generate_for(node_for_t node) {
	LOG(PRN_YLW, "start");
	static size_t num = 0;
	LOG(PRN_YLW, "num = %zu", num);
	if(node.kind == node_decl_for) {
		generate_declaration(*node.declaration_node);
	}
	else {
		generate_expr(*node.expr1);
	}
	print(".Lfor%zu:\n", num);
	generate_expr(*node.expr2);
	test("eax", "eax");
	print("\tje .Lfor%zu\n", num + 1);
	generate_statement(*node.body);
	generate_expr(*node.expr3);
	print("\tjmp .Lfor%zu\n", num);
	num++;
	print(".Lfor%zu:\n", num);
	num++;
	
	LOG(PRN_YLW, "end");
}

void generate_return(node_return_t node) {
	LOG(PRN_YLW, "start");

	generate_expr(*node.expr_node);	
	// mov("edi", "eax"); // i have no idea what this is for and im too scared to remove it permanently
	print("\tleave\n");
	print("\tret\n");

	LOG(PRN_YLW, "end");
}

void generate_label(node_label_t node) {
	LOG(PRN_YLW, "start");

	print(".label_%s: # generate_label\n",
		node.token.value);

	LOG(PRN_YLW, "end");
}

void generate_goto(node_goto_t node) {
	LOG(PRN_YLW, "start");

	print("\tjmp .label_%s # generate_goto\n",
		node.token.value);

	LOG(PRN_YLW, "end");
}

void generate_char_lit(node_char_lit_t node) {
	if(node.token.value[1] != '\\') {
		char buf[4];
		sprintf(buf, "%hhd", node.token.value[1]);
		mov("al", buf);
		return;
	}
	switch(node.token.value[2]) {
	case 'a':
		mov("al", "7");
		return;
	case 'b':
		mov("al", "8");
		return;
	case 'f':
		mov("al", "12");
		return;
	case 'n':
		mov("al", "10");
		return;
	case 'r':
		mov("al", "13");
		return;
	case 't':
		mov("al", "9");
		return;
	case 'v':
		mov("al", "11");
		return;
	case '\\':
		mov("al", "92");
		return;
	case '\'':
		mov("al", "39");
		return;
	case '"':
		mov("al", "34");
		return;
	default:
		LOG(PRN_YLW, "ERROR INVALID ESCAPE SEQUENCE: %c", node.token.value[2]);
		exit(1);
	}
}

void generate_prim_expr(node_prim_expr_t expr) {
	LOG(PRN_YLW, "start");
	switch(expr.kind) {
	case node_int_lit:
		LOG(PRN_YLW, "node_int_lit");
		mov("eax", expr.int_lit_node->token.value);
		break;
	case node_char_lit:
		LOG(PRN_YLW, "node_char_lit");
		generate_char_lit(*expr.char_lit_node);
		break;
	case node_var:
		LOG(PRN_YLW, "node_var");
		LOG(PRN_YLW, "%zu", expr.obj.stack_offset);
		mov(reg_a(expr.obj.type.size), var(expr.obj.stack_offset, expr.obj.type.size));
		break;
	case node_fn_call:
		LOG(PRN_YLW, "node_fn_call");
		print("\tlea rax, [rip + %s]\n", expr.obj.token.value);
		break;
	case node_expr:
		LOG(PRN_YLW, "node_expr");
		generate_expr(*expr.expr_node);
		break;
	default:
		LOG(PRN_YLW, "ERROR: %d", expr.kind);
		exit(1);
	}
	LOG(PRN_YLW, "end");
}

void generate_post_expr(node_post_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_post_expr) {
		LOG(PRN_YLW, "expr.kind == node_prim_expr");
		generate_prim_expr(*expr.prim_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "expr.kind == node_post_expr");
	generate_post_expr(*expr.post_expr_node);
	switch(expr.op) {
	case op_fun:
		LOG(PRN_YLW, "op_fun");
		push("rax");
		if(expr.has_arg_expr_list) {
			generate_arg_expr_list(*expr.arg_expr_list_node);
		}
		pop("rax");
		call("rax");
		break;
	case op_inc:
		LOG(PRN_YLW, "op_inc");
		add(var(expr.post_expr_node->prim_expr_node->obj.stack_offset, expr.post_expr_node->prim_expr_node->obj.type.size), "1");
		break;
	case op_dec:
		LOG(PRN_YLW, "op_dec");
		sub(var(expr.post_expr_node->prim_expr_node->obj.stack_offset, expr.post_expr_node->prim_expr_node->obj.type.size), "1");
		break;
	default:
		LOG(PRN_YLW, "ERROR: %d", expr.op);
		exit(1);
	}

end:
	LOG(PRN_YLW, "end");
}

void generate_unary_expr(node_unary_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_unary_expr) {
		LOG(PRN_YLW, "expr.kind == node_post_expr");
		generate_post_expr(*expr.post_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "ERROR NOT IMPLEMENTED YET");
	
end:
	LOG(PRN_YLW, "end");
}

void generate_cast_expr(node_cast_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_cast_expr) {
		LOG(PRN_YLW, "expr.kind == node_unary_expr");
		generate_unary_expr(*expr.unary_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "expr.kind == node_cast_expr");
	generate_cast_expr(*expr.cast_expr_node);
	if(expr.type.size < expr.cast_expr_node->type.size) {
		LOG(PRN_YLW, "cast is smaller");
	}
	else if(expr.type.size > expr.cast_expr_node->type.size) {
		LOG(PRN_YLW, "cast is bigger");
		movsx(reg_a(expr.type.size), reg_a(expr.cast_expr_node->type.size));
	}
	else {
		LOG(PRN_YLW, "cast is same");
	}

end:
	LOG(PRN_YLW, "end");
}

void generate_mul_expr(node_mul_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_mul_expr) {
		LOG(PRN_YLW, "expr.kind == node_cast_expr");
		generate_cast_expr(*expr.cast_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "expr.kind == node_mul_expr");
	generate_cast_expr(*expr.rhs);
	push("rax");
	generate_mul_expr(*expr.lhs);
	pop("rbx");
	
	switch(expr.op) {
	case op_mul:
		LOG(PRN_YLW, "op_mul");
		imul("eax", "ebx");
		break;
	case op_div:
		LOG(PRN_YLW, "op_div");
		printf("sorry division and modulus doesnt work yet, x86 is weird\n");
		exit(1);
		break;
	case op_mod:
		LOG(PRN_YLW, "op_mod");
		printf("sorry division and modulus doesnt work yet, x86 is weird\n");
		exit(1);
		mov("eax", "edx");
		break;
	default:
		LOG(PRN_YLW, "ERROR: %d", expr.op);
		exit(1);
	}

end:
	LOG(PRN_YLW, "end");
}

void generate_add_expr(node_add_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_add_expr) {
		LOG(PRN_YLW, "expr.kind == node_mul_expr");
		generate_mul_expr(*expr.mul_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "expr.kind == node_add_expr");
	generate_mul_expr(*expr.rhs);
	push("rax");
	generate_add_expr(*expr.lhs);
	pop("rbx");

	switch(expr.op) {
	case op_add:
		LOG(PRN_YLW, "op_add");
		add("eax", "ebx");
		break;
	case op_sub:
		LOG(PRN_YLW, "op_sub");
		sub("eax", "ebx");
		break;
	default:
		LOG(PRN_YLW, "ERROR: %d", expr.op);
		exit(1);
	}

end:
	LOG(PRN_YLW, "end");
}

void generate_relat_expr(node_relat_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_relat_expr) {
		LOG(PRN_YLW, "expr.kind == node_add_expr");
		generate_add_expr(*expr.add_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "expr.kind == node_relat_expr");
	generate_add_expr(*expr.rhs);
	push("rax");
	generate_relat_expr(*expr.lhs);
	pop("rbx");

	switch(expr.op) {
	case op_g:
		LOG(PRN_YLW, "op_g");
		cmp("eax", "ebx");
		setg("al");
		movzx("eax", "al");
		goto end;
	case op_ge:
		LOG(PRN_YLW, "op_ge");
		cmp("eax", "ebx");
		setge("al");
		movzx("eax", "al");
		goto end;
	case op_l:
		LOG(PRN_YLW, "op_l");
		cmp("eax", "ebx");
		setl("al");
		movzx("eax", "al");
		goto end;
	case op_le:
		LOG(PRN_YLW, "op_le");
		cmp("eax", "ebx");
		setle("al");
		movzx("eax", "al");
		goto end;
	default:
		LOG(PRN_YLW, "ERROR: %d", expr.op);
		exit(1);
	}
	
end:
	LOG(PRN_YLW, "end");
}

void generate_equal_expr(node_equal_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind != node_equal_expr) {
		LOG(PRN_YLW, "expr.kind == node_relat_expr");
		generate_relat_expr(*expr.relat_expr_node);
		goto end;
	}
	LOG(PRN_YLW, "expr.kind == node_equal_expr");
	generate_relat_expr(*expr.rhs);
	push("rax");
	generate_equal_expr(*expr.lhs);
	pop("rdi");
	switch(expr.op) {
	case op_equ:
		LOG(PRN_YLW, "op_equ");
		cmp("eax", "ebx");
		sete("al");
		movzx("eax", "al");
		break;
	case op_neq:
		LOG(PRN_YLW, "op_neq");
		cmp("eax", "ebx");
		setne("al");
		movzx("eax", "al");
		break;
	default:
		LOG(PRN_YLW, "ERROR: %d", expr.op);
		exit(1);
	}

end:
	LOG(PRN_YLW, "end");
}

void generate_assign_expr(node_assign_expr_t expr) {
	LOG(PRN_YLW, "start");

	if(expr.kind == node_equal_expr) {
		generate_equal_expr(*expr.equal_expr_node);
	}
	else {
		generate_equal_expr(*expr.rhs);
		mov(var(expr.lhs.stack_offset, expr.lhs.type.size), reg_a(expr.lhs.type.size));
	}

	LOG(PRN_YLW, "end");
}

void generate_arg_expr_list(node_arg_expr_list_t expr) {
	LOG(PRN_YLW, "start");

	for(int i = 0; i < expr.assign_expr_nodes.length; i++) {
		generate_assign_expr(*expr.assign_expr_nodes.value[i]);
		mov(arg_reg64[i], "rax");
	}

	LOG(PRN_YLW, "start");
}

void generate_expr(node_expr_t expr) {
	LOG(PRN_YLW, "start");
	generate_assign_expr(*expr.assign_expr_node);
	LOG(PRN_YLW, "end");
}
