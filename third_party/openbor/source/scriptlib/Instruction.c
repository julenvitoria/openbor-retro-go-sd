/*
 * OpenBOR - http://www.LavaLit.com
 * -----------------------------------------------------------------------
 * Licensed under the BSD license, see LICENSE in OpenBOR root for details.
 *
 * Copyright (c) 2004 - 2011 OpenBOR Team
 */

#include "Instruction.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef struct PoolText {
	struct PoolText *next;
	Token token;		/* cut after the end of its text: never copy it as a struct */
} PoolText;

static Token no_token = {.theType = END_OF_TOKENS };	/* shared by every instruction without one */

static Token *pool_get(TextPool * pool, MY_TOKEN_TYPE type, const char *text) {
	PoolText *t;
	const char *c;
	unsigned h = type;
	for(c = text; *c; c++)
		h = h * 31 + (unsigned char) *c;
	h %= 64;
	for(t = pool->buckets[h]; t; t = t->next)
		if(t->token.theType == type && !strcmp(t->token.theSource, text))
			return &t->token;
	t = calloc(1, offsetof(PoolText, token) + offsetof(Token, theSource) + (c - text) + 1);
	t->token.theType = type;
	memcpy((char *) t + offsetof(PoolText, token) + offsetof(Token, theSource), text, c - text);
	t->next = pool->buckets[h];
	pool->buckets[h] = t;
	return &t->token;
}

/* the position is that of the first token with this text */
Token *TextPool_Token(TextPool * pool, const Token * pToken) {
	Token *token;
	if(!pToken || pToken == &no_token)
		return &no_token;
	token = pool_get(pool, pToken->theType, pToken->theSource);
	if(!token->theTextPosition.row) {
		token->theTextPosition = pToken->theTextPosition;
		token->charOffset = pToken->charOffset;
	}
	return token;
}

char *TextPool_String(TextPool * pool, const char *text) {
	return text ? pool_get(pool, END_OF_TOKENS, text)->theSource : NULL;
}

void TextPool_Clear(TextPool * pool) {
	PoolText *t, *next;
	int i;
	for(i = 0; i < 64; i++) {
		for(t = pool->buckets[i]; t; t = next) {
			next = t->next;
			free(t);
		}
		pool->buckets[i] = NULL;
	}
}

void Instruction_InitViaToken(Instruction * pins, OpCode code, Token * pToken) {
	memset(pins, 0, sizeof(Instruction));
	pins->OpCode = code;
	pins->theToken = pToken ? pToken : &no_token;
}

void Instruction_InitViaLabel(Instruction * pins, OpCode code, char* label) {
	memset(pins, 0, sizeof(Instruction));
	pins->OpCode = code;
	pins->theToken = &no_token;
	pins->Label = label;
}

void Instruction_Clear(Instruction * pins) {
	if(pins->theVal) {
		ScriptVariant_Clear(pins->theVal);
		if(!pins->packed)
			free((void *) pins->theVal);
	}
	if(pins->compiled) {
		if((pins->OpCode == CONSTSTR || pins->OpCode == CONSTDBL || pins->OpCode == CONSTINT) && pins->theVal2) {
			ScriptVariant_Clear(pins->theVal2);
			if(!pins->packed)
				free((void *) pins->theVal2);
		}
		if(pins->OpCode == CALL)
			freeSolidList(pins->theSolidListOfRefList);
	}
	if(!pins->packed)
		memset(pins, 0, sizeof(Instruction));
}

/* GNW: half of a script as it is parsed: an instruction with nothing but its
   code. One of each for all the scripts: never written nor freed. */
static const Instruction plain[] = {
	{.OpCode = NOOP,.theToken = &no_token },
	{.OpCode = PUSH,.theToken = &no_token },
	{.OpCode = POP,.theToken = &no_token },
	{.OpCode = IMMEDIATE,.theToken = &no_token },
	{.OpCode = DEFERRED,.theToken = &no_token },
	{.OpCode = RET,.theToken = &no_token },
	{.OpCode = CLEAN,.theToken = &no_token },
};

#define PLAINS ((int) (sizeof(plain) / sizeof(plain[0])))

Instruction *Instruction_Plain(OpCode code) {
	int i;
	for(i = 0; i < PLAINS; i++)
		if(plain[i].OpCode == code)
			return (Instruction *) &plain[i];
	return NULL;
}

int Instruction_IsPlain(const Instruction * pins) {
	return pins >= plain && pins < plain + PLAINS;
}

void Instruction_Free(Instruction * pins) {
	if(Instruction_IsPlain(pins))
		return;
	Instruction_Clear(pins);
	if(!pins->packed)
		free(pins);
}

/* the bytes of a compiled instruction that its opcode uses */
size_t Instruction_Used(const Instruction * pins) {
	switch (pins->OpCode) {
		case DATA:
		case PARAM:
		case CHECKARG:
			return offsetof(Instruction, theRef);
		case LOAD:
		case INC:
		case DEC:
		case POS:
		case NEG:
		case NOT:
			return offsetof(Instruction, theRef2);
		case SAVE:
		case MUL:
		case DIV:
		case MOD:
		case ADD:
		case SUB:
		case GE:
		case LE:
		case LT:
		case GT:
		case EQ:
		case NE:
		case OR:
		case AND:
		case JUMP:
		case JUMPR:
		case Branch_FALSE:
		case Branch_TRUE:
			return offsetof(Instruction, theToken);
		case CONSTSTR:
		case CONSTDBL:
		case CONSTINT:
		case NOOP:
			return offsetof(Instruction, Label);
		default:
			return sizeof(Instruction);
	}
}

int htoi(const char *src) {
	int len;
	int temp, ret;
	const char *ptr;

	len = strlen(src);
	if(len < 3 || src[0] != '0' || (src[1] != 'x' && src[1] != 'X'))
		return 0;

	ptr = src + len - 1;
	if(*ptr == 'U' || *ptr == 'u' || *ptr == 'l' || *ptr == 'L')
		ptr--;

	for(temp = 1, ret = 0; ptr != src + 1; ptr--) {
		if(*ptr <= '9' && *ptr >= '0') {
			ret += (*ptr - '9' + 9) * temp;
		} else if(*ptr <= 'f' && *ptr >= 'a') {
			ret += (*ptr - 'f' + 0xf) * temp;
		} else if(*ptr <= 'F' && *ptr >= 'A') {
			ret += (*ptr - 'F' + 0xf) * temp;
		} else
			return 0;
		temp *= 16;
	}
	return ret;

}

void Instruction_NewData(Instruction * pins) {
	if(pins->theVal)
		return;
	pins->theVal = (ScriptVariant *) malloc(sizeof(ScriptVariant));
	ScriptVariant_Init(pins->theVal);
}

void Instruction_NewData2(Instruction * pins) {
	if(pins->theVal2)
		return;
	pins->theVal2 = (ScriptVariant *) malloc(sizeof(ScriptVariant));
	ScriptVariant_Init(pins->theVal2);
}


//'compile' constant to improve speed
void Instruction_ConvertConstant(Instruction * pins, const Token * theToken, const char *Label) {
	ScriptVariant *pvar;
	if(pins->theVal)
		return;		//already have the constant as a variant
	if(pins->OpCode == CONSTDBL) {
		pvar = (ScriptVariant *) malloc(sizeof(ScriptVariant));
		ScriptVariant_Init(pvar);
		ScriptVariant_ChangeType(pvar, VT_DECIMAL);
		if(theToken->theType != END_OF_TOKENS)
			pvar->dblVal = (double) atof(theToken->theSource);
		else
			pvar->dblVal = (double) atof(Label);
	} else if(pins->OpCode == CONSTINT || pins->OpCode == CHECKARG) {
		pvar = (ScriptVariant *) malloc(sizeof(ScriptVariant));
		ScriptVariant_Init(pvar);
		ScriptVariant_ChangeType(pvar, VT_INTEGER);
		if(theToken->theType != END_OF_TOKENS) {
			if(theToken->theType == TOKEN_HEXCONSTANT)
				pvar->lVal = (s32) htoi(theToken->theSource);
			else
				pvar->lVal = (s32) atoi(theToken->theSource);
		} else {
			if(Label[1] == 'x' || Label[1] == 'X')
				pvar->lVal = (s32) htoi(Label);
			else
				pvar->lVal = (s32) atoi(Label);
		}
	} else if(pins->OpCode == CONSTSTR) {
		pvar = (ScriptVariant *) malloc(sizeof(ScriptVariant));
		ScriptVariant_Init(pvar);
		ScriptVariant_ChangeType(pvar, VT_STR);
		strcpy(StrCache_Get(pvar->strVal), theToken->theSource);
	} else
		return;
	pins->theVal = pvar;
}


void Instruction_ToString(Instruction * pins, char* strRep) {
	strRep[0] = 0;

	switch (pins->OpCode) {
		case CONSTSTR:
			strcpy(strRep, "CONSTSTR ");
			break;
		case CONSTDBL:
			strcpy(strRep, "CONSTDBL ");
			break;
		case CONSTINT:
			strcpy(strRep, "CONSTINT ");
			break;
		case LOAD:
			strcpy(strRep, "LOAD ");
			break;
		case SAVE:
			strcpy(strRep, "SAVE ");
			break;
		case INC:
			strcpy(strRep, "INC ");
			break;
		case DEC:
			strcpy(strRep, "DEC ");
			break;
		case FIELD:
			strcpy(strRep, "FIELD ");
			break;
		case CALL:
			strcpy(strRep, "CALL ");
			break;
		case POS:
			strcpy(strRep, "POS ");
			break;
		case NEG:
			strcpy(strRep, "NEG ");
			break;
		case NOT:
			strcpy(strRep, "NOT ");
			break;
		case MUL:
			strcpy(strRep, "MUL ");
			break;
		case MOD:
			strcpy(strRep, "MOD ");
			break;
		case DIV:
			strcpy(strRep, "DIV ");
			break;
		case ERR:
			strcpy(strRep, "ERR ");
			break;
		case ADD:
			strcpy(strRep, "ADD ");
			break;
		case SUB:
			strcpy(strRep, "SUB ");
			break;
		case JUMP:
			strcpy(strRep, "JUMP ");
			break;
		case GE:
			strcpy(strRep, "GE ");
			break;
		case LE:
			strcpy(strRep, "LE ");
			break;
		case LT:
			strcpy(strRep, "LT ");
			break;
		case GT:
			strcpy(strRep, "GT ");
			break;
		case EQ:
			strcpy(strRep, "EQ ");
			break;
		case NE:
			strcpy(strRep, "NE ");
			break;
		case OR:
			strcpy(strRep, "OR ");
			break;
		case AND:
			strcpy(strRep, "AND ");
			break;
		case NOOP:
			strcpy(strRep, "NOOP ");
			break;
		case PUSH:
			strcpy(strRep, "PUSH ");
			break;
		case POP:
			strcpy(strRep, "POP ");
			break;
		case Branch_FALSE:
			strcpy(strRep, "Branch_FALSE ");
			break;
		case Branch_TRUE:
			strcpy(strRep, "Branch_TRUE ");
			break;
		case DATA:
			strcpy(strRep, "DATA ");
			break;
		case PARAM:
			strcpy(strRep, "PARAM ");
			break;
		case IMMEDIATE:
			strcpy(strRep, "IMMEDIATE ");
			break;
		case DEFERRED:
			strcpy(strRep, "DEFERRED ");
			break;
		case RET:
			strcpy(strRep, "RET ");
			break;
		case CHECKARG:
			strcpy(strRep, "CHECKARG ");
			break;
		case CLEAN:
			strcpy(strRep, "CLEAN ");
			break;
		case JUMPR:
			strcpy(strRep, "JUMPR ");
			break;
		default:
			break;
	}

	//If the label isn't NULL, then copy that into the buffer as well
	if(pins->Label && pins->Label[0])
		strcat(strRep, pins->Label);
	if(pins->theToken && pins->theToken->theType != END_OF_TOKENS)
		strcat(strRep, pins->theToken->theSource);

}
