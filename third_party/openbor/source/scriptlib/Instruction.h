/*
 * OpenBOR - http://www.LavaLit.com
 * -----------------------------------------------------------------------
 * Licensed under the BSD license, see LICENSE in OpenBOR root for details.
 *
 * Copyright (c) 2004 - 2011 OpenBOR Team
 */

#ifndef INSTRUCTION_H
#define INSTRUCTION_H
#include "depends.h"
#include "Lexer.h"
#include "List.h"
#include "SolidList.h"
#include "ScriptVariant.h"

typedef const char* Label;

typedef enum OpCode { CONSTSTR, CONSTDBL, CONSTINT, LOAD, SAVE, INC, DEC, FIELD, CALL, POS, NEG,
	NOT, MUL, DIV, MOD, ERR, ADD, SUB, JUMP, GE, LE, LT, GT, EQ, NE, OR,
	AND, NOOP, PUSH, POP, Branch_FALSE, Branch_TRUE, DATA, PARAM,
	IMMEDIATE, DEFERRED, RET, CHECKARG, CLEAN, JUMPR
} OpCode;

/* GNW: the texts of a script's instructions, each kept once: the same names
   come back hundreds of times. They live until the script is compiled. */
typedef struct TextPool {
	struct PoolText *buckets[64];
} TextPool;

Token *TextPool_Token(TextPool * pool, const Token * pToken);
char *TextPool_String(TextPool * pool, const char *text);
void TextPool_Clear(TextPool * pool);

/* GNW: a script has thousands of these. What is only needed to compile it
   shares its place with what is only there once compiled. The order is by how
   many opcodes use each: Interpreter_Finish() cuts them after the last one
   theirs does (Instruction_Used). */
typedef struct Instruction {
	OpCode OpCode:8;
	unsigned compiled:1;	/* which side of the unions holds */
	unsigned entry:1;	/* the NOOP a function of an import starts with */
	unsigned packed:1;	/* in a script's block, with its values: not to be freed */
	ScriptVariant *theVal;
	ScriptVariant *theRef;
	union {
		ScriptVariant *theRef2;	/* binary operators, SAVE */
		int theJumpTargetIndex;
		int size;	/* entry: how many instructions the function has */
		struct Instruction **ptheJumpTarget;	/* CALL and the jumps */
	};
	union {
		Token *theToken;	/* until compiled, a TextPool's */
		ScriptVariant *theVal2;	/* CONSTSTR, CONSTDBL, CONSTINT */
		s32(*functionRef) (ScriptVariant **, ScriptVariant **, int);	/* CALL */
		struct Interpreter *caller;	/* entry: who is running it, or NULL */
	};
	union {
		char *Label;	/* until compiled, a TextPool's or NULL */
		SolidList *theSolidListOfRefList;	/* CALL */
	};
} Instruction;

size_t Instruction_Used(const Instruction * pins);


void Instruction_InitViaToken(Instruction * pins, OpCode code, Token * pToken);
void Instruction_InitViaLabel(Instruction * pins, OpCode code, char* label);
void Instruction_Clear(Instruction * pins);
Instruction *Instruction_Plain(OpCode code);
int Instruction_IsPlain(const Instruction * pins);
void Instruction_Free(Instruction * pins);

void Instruction_NewData(Instruction * pins);
void Instruction_NewData2(Instruction * pins);
void Instruction_ConvertConstant(Instruction * pins, const Token * theToken, const char *Label);

void Instruction_ToString(Instruction * pins, char* strRep);
#endif
