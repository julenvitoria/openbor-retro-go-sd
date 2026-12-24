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
   shares its place with what is only there once compiled. */
typedef struct Instruction {
	OpCode OpCode:8;
	unsigned compiled:1;	/* which side of the unions holds */
	union {
		Token *theToken;	/* until compiled, a TextPool's */
		ScriptVariant *theVal2;	/* CONSTSTR, CONSTDBL, CONSTINT */
		s32(*functionRef) (ScriptVariant **, ScriptVariant **, int);	/* CALL */
	};
	union {
		char *Label;	/* until compiled, a TextPool's or NULL */
		SolidList *theSolidListOfRefList;	/* CALL */
	};
	ScriptVariant *theVal;
	ScriptVariant *theRef;
	union {
		ScriptVariant *theRef2;	/* binary operators, SAVE */
		int theJumpTargetIndex;
		struct Instruction **ptheJumpTarget;	/* CALL and the jumps */
	};
} Instruction;


void Instruction_InitViaToken(Instruction * pins, OpCode code, Token * pToken);
void Instruction_InitViaLabel(Instruction * pins, OpCode code, char* label);
void Instruction_Clear(Instruction * pins);

void Instruction_NewData(Instruction * pins);
void Instruction_NewData2(Instruction * pins);
void Instruction_ConvertConstant(Instruction * pins, const Token * theToken, const char *Label);

void Instruction_ToString(Instruction * pins, char* strRep);
#endif
