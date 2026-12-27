/*
 * OpenBOR - http://www.LavaLit.com
 * -----------------------------------------------------------------------
 * Licensed under the BSD license, see LICENSE in OpenBOR root for details.
 *
 * Copyright (c) 2004 - 2011 OpenBOR Team
 */

#include "Interpreter.h"
#include "ImportCache.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

void Interpreter_Init(Interpreter * pinterpreter, const char* name, List * pflist) {
	memset(pinterpreter, 0, sizeof(Interpreter));
	StackedSymbolTable_Init(&(pinterpreter->theSymbolTable), name);
	pinterpreter->ptheFunctionList = pflist;
	List_Init(&(pinterpreter->theImportList));
	pinterpreter->theImportList.no_hash = 1;	// one or two: find_import() goes through them
	List_Init(&(pinterpreter->theInstructionList));
	pinterpreter->theInstructionList.no_hash = 1;	// the parser keeps the labels
	pinterpreter->theInstructionList.no_strdup = 1;	// and their text
	List_Init(&(pinterpreter->paramList));
	Stack_Init(&(pinterpreter->theDataStack));
	Stack_Init(&(pinterpreter->theLabelStack));
	pp_context_init(&(pinterpreter->theContext));
}

static void free_parser(Interpreter * pinterpreter) {
	if(!pinterpreter->theParser)
		return;
	Parser_Clear(pinterpreter->theParser);
	free(pinterpreter->theParser);
	pinterpreter->theParser = NULL;
}

/* GNW: a piece of a finished script: instructions one after the other, each
   with its values behind it */
typedef struct CodeBlock {
	struct CodeBlock *next;
} CodeBlock;

#define BLOCK_BYTES 1008

void Interpreter_Clear(Interpreter * pinterpreter) {
	CodeBlock *block;
	int i, size;
	Instruction *pinstruction = NULL;
	ScriptVariant *pvariant = NULL;

	pp_context_destroy(&(pinterpreter->theContext));

	StackedSymbolTable_Clear(&(pinterpreter->theSymbolTable));
	Interpreter_ClearImports(pinterpreter);
	if(pinterpreter->theSolidListOfInstructionList) {
		size = pinterpreter->theSolidListOfInstructionList->size;
		for(i = 0; i < size; i++) {
			Instruction_Free(pinterpreter->theSolidListOfInstructionList->solidlist[i]);
			pinterpreter->theSolidListOfInstructionList->solidlist[i] = NULL;
		}
	} else {
		FOREACH(pinterpreter->theInstructionList,
			pinstruction = (Instruction *) List_Retrieve(&(pinterpreter->theInstructionList));
			Instruction_Free(pinstruction); pinstruction = NULL;);
	}
	while(!Stack_IsEmpty(&(pinterpreter->theDataStack))) {
		pvariant = (ScriptVariant *) Stack_Top(&(pinterpreter->theDataStack));
		ScriptVariant_Clear(pvariant);
		free((void *) pvariant);
		Stack_Pop(&(pinterpreter->theDataStack));
	}
	List_Clear(&(pinterpreter->theLabelStack));
	List_Clear(&(pinterpreter->theInstructionList));
	List_Clear(&(pinterpreter->paramList));
	freeSolidList(pinterpreter->theSolidListOfInstructionList);
	for(i = 0; i < pinterpreter->constantCount; i++)
		ScriptVariant_Clear(&pinterpreter->theConstants[i]);
	free(pinterpreter->theConstants);
	free(pinterpreter->theExports);
	while((block = pinterpreter->theBlocks)) {
		pinterpreter->theBlocks = block->next;
		free(block);
	}
	free_parser(pinterpreter);
	memset(pinterpreter, 0, sizeof(Interpreter));
}


/******************************************************************************
*  ParseText -- This method parses the text in scriptText into a string of
*               byte-codes for the interpreter to execute.
*  Parameters: scriptText -- an const char* containing the script to be parsed.
*              startingLineNumber -- The line number the script starts on
*                                    (For use in HTML-based scripts)
*              dwSourceContext -- u32 which contains a host provided context
*                                 for the script being parsed.
*  Returns: E_FAIL if parser errors found else S_OK
******************************************************************************/
s32 Interpreter_ParseText(Interpreter * pinterpreter, char* scriptText, u32 startingLineNumber, const char* path) {

	//Parse the script
	if(!pinterpreter->theParser) {
		pinterpreter->theParser = malloc(sizeof(Parser));
		Parser_Init(pinterpreter->theParser);
	}
	Parser_ParseText(pinterpreter->theParser, &(pinterpreter->theContext),
			 &(pinterpreter->theInstructionList), scriptText, startingLineNumber, path);

	if(pinterpreter->theParser->errorFound)
		return E_FAIL;
	else
		return S_OK;
}

/******************************************************************************
*  PutValue -- This method copies the VARIANT in pValue into the symbol
*  designated by variable.
*  Parameters: variable -- a const char* which denotes which symbol to copy this
*                          value into.
*              pValue -- a pointer to a ScriptVariant which contains the value
*                        to be copied into the symbol.
*  Returns: S_OK
*           E_INVALIDARG
*           E_FAIL
******************************************************************************/
s32 Interpreter_PutValue(Interpreter * pinterpreter, const char* variable, ScriptVariant * pValue, int refFlag) {
	s32 hr = E_FAIL;
	Instruction *pref = NULL;
	Symbol *pSymbol = NULL;
	//Check arguments
	if((pValue == NULL) || (variable == NULL)) {
		hr = E_FAIL;
	} else {
		//Get the CSymbol that contains the VARIANT we need
		pref = (Instruction *) List_Retrieve(&(pinterpreter->theInstructionList));
		if(refFlag && pref->theRef) {
			*(pref->theRef) = *pValue;
			hr = S_OK;
		} else if(StackedSymbolTable_FindSymbol(&(pinterpreter->theSymbolTable), variable, &pSymbol)) {
			//Copy the valye from the argument to the CSymbol
			ScriptVariant_Copy(&(pSymbol->var), pValue);
			if(refFlag && pSymbol->theRef)
				pref->theRef = pSymbol->theRef->theVal;
			hr = S_OK;
		}
	}

	return hr;
}

/******************************************************************************
*  GetValue -- This method copies the VARIANT in the symbol designated by
*              variable into the ScriptVariant.
*  Parameters: variable -- a const char* which denotes which symbol to copy this
*                          value from.
*              pValue -- a pointer to a ScriptVariant into which to copy the
*                        value.
*  Returns: S_OK
*           E_INVALIDARG
*           E_FAIL
******************************************************************************/
s32 Interpreter_GetValue(Interpreter * pinterpreter, const char* variable, ScriptVariant * pValue) {
	s32 hr = E_FAIL;

	//Get the CSymbol that contains the VARIANT we need
	Symbol *pSymbol = NULL;

	if(StackedSymbolTable_FindSymbol(&(pinterpreter->theSymbolTable), variable, &pSymbol)) {
		//Copy the value from the symbol to the result VARIANT
		ScriptVariant_Copy(pValue, &(pSymbol->var));
		hr = S_OK;
	}

	return hr;
}

s32 Interpreter_GetValueByRef(Interpreter * pinterpreter, const char* variable, ScriptVariant ** ppValue) {
	s32 hr = E_FAIL;

	//Get the CSymbol that contains the VARIANT we need
	Symbol *pSymbol = NULL;

	if(StackedSymbolTable_FindSymbol(&(pinterpreter->theSymbolTable), variable, &pSymbol)) {
		//Copy the value from the symbol to the result VARIANT
		*ppValue = pSymbol->theRef->theVal;
		hr = S_OK;
	}

	return hr;
}

/* GNW: the values of a function live in its instructions, and an import's are
   the same for all the scripts that call it. When one of them calls a function
   that another one is still running (it has spawned an entity, whose script
   starts at once), what the first has in it is put aside until the second is
   done, as if each had its own copy. */
static ScriptVariant *function_value(Instruction * pins) {
	switch (pins->OpCode) {
		case CONSTSTR:
		case CONSTDBL:
		case CONSTINT:
			return pins->theVal2;
		case CHECKARG:	// a constant
		case NOOP:
			return NULL;
		default:
			return pins->theVal;
	}
}

static ScriptVariant *put_aside(Instruction ** entry) {
	int i, size = (*entry)->size;
	ScriptVariant *var, *saved = malloc(sizeof(ScriptVariant) * size);
	for(i = 0; i < size; i++) {
		if(!(var = function_value(entry[i])))
			continue;
		saved[i] = *var;	// a string goes with it
		ScriptVariant_Init(var);
	}
	return saved;
}

static void put_back(Instruction ** entry, ScriptVariant * saved) {
	int i, size = (*entry)->size;
	ScriptVariant *var;
	for(i = 0; i < size; i++) {
		if(!(var = function_value(entry[i])))
			continue;
		ScriptVariant_Clear(var);
		*var = saved[i];
	}
	free(saved);
}

/******************************************************************************
*  Call -- This method calls the method designated by variable, assuming it
*          exists in the script somewhere.  If there is a return value, it is
*          placed into the pRetValue ScriptVariant.
*  Parameters: method -- a const char* which denotes the method to call
*              pRetValue -- a pointer to a ScriptVariant which accepts the
*                           return value, if any.
*  Returns: S_OK
*           E_FAIL
******************************************************************************/
s32 Interpreter_Call(Interpreter * pinterpreter) {
	s32 hr = E_FAIL;
	Instruction **temp = pinterpreter->pCurrentCall;
	Instruction **pCurrentCall = (Instruction **) (pinterpreter->pCurrentInstruction);
	Instruction *currentCall, **entry;
	ScriptVariant *pretvar, *saved = NULL;
	Interpreter *busy;

	if(pCurrentCall == NULL) {
		pinterpreter->bCallCompleted = FALSE;
		return E_FAIL;
	}
	pinterpreter->pCurrentCall = pCurrentCall;
	currentCall = *((Instruction **) (pinterpreter->pCurrentInstruction));
	//Search for the specified entry point.
	if(currentCall->ptheJumpTarget) {
		entry = pinterpreter->pCurrentInstruction = currentCall->ptheJumpTarget;
		if((*entry)->entry) {
			busy = (*entry)->caller;
			if(busy && busy != pinterpreter)
				saved = put_aside(entry);
			(*entry)->caller = pinterpreter;
			hr = Interpreter_EvaluateCall(pinterpreter);
			if(saved)
				put_back(entry, saved);
			(*entry)->caller = busy;
		} else
			hr = Interpreter_EvaluateCall(pinterpreter);
	} else if(currentCall->functionRef) {
		pretvar = currentCall->theVal;
		hr = currentCall->functionRef(currentCall->theSolidListOfRefList ? (ScriptVariant **) currentCall->
					      theSolidListOfRefList->solidlist : NULL, &(pretvar),
					      (int) currentCall->theRef->lVal);
		if(FAILED(hr)) {
			List_Includes(pinterpreter->ptheFunctionList, currentCall->functionRef);
			printf("Script function '%s' returned an exception, check the manual for details.\n",
			       List_GetName(pinterpreter->ptheFunctionList));
		}
	} else {
		pinterpreter->bCallCompleted = FALSE;
		return E_FAIL;
	}
	//jump back
	if(SUCCEEDED(hr)) {
		pinterpreter->pCurrentInstruction = pCurrentCall;
	}
	pinterpreter->pCurrentCall = temp;

	//Reset the m_bCallCompleted flag back to false
	pinterpreter->bCallCompleted = FALSE;

	return hr;
}


/******************************************************************************
*  EvaluateImmediate -- This method scans the instruction list and evaluates
*  any immediate code that may be present.  In the instruction list, immediate
*  code is preceeded by an IMMEDIATE instruction, and followed by a DEFERRED
*  instruction.
*  Parameters: none
*  Returns: S_OK
*           E_FAIL
******************************************************************************/
s32 Interpreter_EvaluateImmediate(Interpreter * pinterpreter) {
	bool bImmediate = FALSE;
	s32 hr = S_OK;
	Instruction *pInstruction = NULL;
	int size, index;

	if(pinterpreter->bHasImmediateCode) {
		//Run through all the instructions in the list, only executing those wrapped
		//by IMMEDIATE and DEFERRED.
		size = pinterpreter->theSolidListOfInstructionList->size;
		for(index = 0; index < size; index++) {
			pInstruction = (Instruction *) (pinterpreter->theSolidListOfInstructionList->solidlist[index]);
			//Check the current mode
			if(pInstruction->OpCode == IMMEDIATE)
				bImmediate = TRUE;
			else if(pInstruction->OpCode == DEFERRED)
				bImmediate = FALSE;

			//If the current mode is Immediate, then evaluate the instruction
			if(bImmediate) {
				pinterpreter->pCurrentInstruction =
				    ((Instruction **) pinterpreter->theSolidListOfInstructionList->solidlist) + index;
				hr = Interpreter_EvalInstruction(pinterpreter);
			}
			//If we failed, then we need to break out of this loop
			if(FAILED(hr))
				break;
		}
	}
	//The "main" function isn't technically immediate code, but it is the well
	//known entry point into C code, so we call it as part of immediate execution.
	//Don't call "main" if it has already been called once.
	if(!pinterpreter->bMainCompleted) {
		if(pinterpreter->pMainEntry) {
			pinterpreter->pCurrentInstruction = pinterpreter->pMainEntry;
			hr = Interpreter_EvaluateCall(pinterpreter);
		} else
			hr = E_FAIL;
		if(SUCCEEDED(hr))
			//Set the m_bMainCompleted flag
			pinterpreter->bMainCompleted = TRUE;
		//else printf("error: %s\n", pinterpreter->theSymbolTable.name);
		pinterpreter->bCallCompleted = FALSE;
	}

	return hr;
}

/******************************************************************************
*  EvaluateCall -- This method evaluates the byte-code of a single call into
*  this interpreter.
*  Parameters: none
*  Returns: S_OK
*           E_FAIL
******************************************************************************/
s32 Interpreter_EvaluateCall(Interpreter * pinterpreter) {
	s32 hr = S_OK;
	//Evaluate instructions until an error occurs or until the m_bCallCompleted
	//flag is set to true.
	while((SUCCEEDED(hr)) && (!pinterpreter->bCallCompleted)) {
		hr = Interpreter_EvalInstruction(pinterpreter);
	}
	return hr;
}


/******************************************************************************
*  UNARYOP -- The unary ops( +, -, !, etc. ) all work the same, so this macro
*  helps clean up the code.  It pops one value off the stack, applies the
*  specified operator to it, and pushes the result.
******************************************************************************/
//only 'compile', dont realy use the operator.
#define COMPILEUNARYOP \
	if (pinterpreter->theDataStack.size >= 1){ \
		pSVar1 = own_value(Stack_Top(&(pinterpreter->theDataStack))); \
		pInstruction->theRef = pSVar1;\
	} else hr = E_FAIL;

   //else
   //HandleRuntimeError( pInstruction, STACK_FAILURE, this );

#define UNARYOP(x) \
	x(pInstruction->theRef);


/******************************************************************************
*  BINARYOP -- The binary ops( +, -, <, ==, etc. ) all work the same, so this
*  macro helps clean up the code.  It pops two values off the stack, applies
*  the specified operator to them, and pushes the result.
******************************************************************************/
//only 'compile', dont realy use the operator
#define COMPILEBINARYOP \
	if (pinterpreter->theDataStack.size >= 2){ \
		pSVar2 = value_of(Stack_Top(&(pinterpreter->theDataStack))); \
		Stack_Pop(&(pinterpreter->theDataStack)); \
		pSVar1 = value_of(Stack_Top(&(pinterpreter->theDataStack))); \
		Stack_Pop(&(pinterpreter->theDataStack)); \
		pRetVal = (ScriptVariant*)malloc(sizeof(ScriptVariant));\
		ScriptVariant_Init(pRetVal);\
		Stack_Push(&(pinterpreter->theDataStack),(void*)pInstruction); \
		pInstruction->theVal = pRetVal;\
		pInstruction->theRef = pSVar1;\
		pInstruction->theRef2 = pSVar2;\
	} else hr = E_FAIL;

   //else
   //HandleRuntimeError( pInstruction, STACK_FAILURE, this );

#define BINARYOP(x)  \
	ScriptVariant_Copy(pInstruction->theVal, x(pInstruction->theRef, pInstruction->theRef2));

#define ISCONST(x) ((x)->OpCode == CONSTSTR || (x)->OpCode == CONSTDBL || (x)->OpCode == CONSTINT)

/* GNW: while compiling, the data stack holds the instruction each value comes
   from. A constant is copied before each use only for who may change it (a
   unary operator, and see Script_MapConstants()); the others read the
   constant. */

static ScriptVariant *value_of(Instruction * from) {
	if(!from)
		return NULL;
	return ISCONST(from) && from->theVal2 ? from->theVal2 : from->theVal;
}

static ScriptVariant *own_value(Instruction * from) {
	if(from && ISCONST(from) && !from->theVal2) {
		Instruction_NewData2(from);
		ScriptVariant_Copy(from->theVal2, from->theVal);
	}
	return value_of(from);
}

/* the labels by name */
#define LABEL_BUCKETS 64
typedef struct {
	ParsedLabel *labels;
	int buckets[LABEL_BUCKETS];
} labeltable_t;

static unsigned label_hash(const char *name) {
	unsigned h = 0;
	while(*name)
		h = h * 31 + (unsigned char) *name++;
	return h % LABEL_BUCKETS;
}

static void hash_labels(labeltable_t * table, ParsedCode * code) {
	unsigned h;
	int i;
	for(i = 0; i < LABEL_BUCKETS; i++)
		table->buckets[i] = -1;
	table->labels = code->labels;
	// backwards, so the first of two equal labels is the one found
	for(i = code->labelcount - 1; i >= 0; i--) {
		h = label_hash(code->labels[i].name);
		code->labels[i].next = table->buckets[h];
		table->buckets[h] = i;
	}
}

static Instruction **find_label(labeltable_t * table, SolidList * solid, const char *name) {
	int i;
	if(!name)
		return NULL;
	for(i = table->buckets[label_hash(name)]; i >= 0; i = table->labels[i].next)
		if(!strcmp(table->labels[i].name, name))
			return (Instruction **) &(solid->solidlist[table->labels[i].target]);
	return NULL;
}

/* the functions of an import by name: their labels go once it is compiled */
static void export_functions(Interpreter * pinterpreter, ParsedCode * code, SolidList * solid) {
	Instruction *pins;
	ExportedFunction *e;
	size_t bytes = 0;
	char *names;
	int i, pass, count = 0;

	for(pass = 0; pass < 2; pass++) {
		if(pass) {
			if(!count)
				return;
			e = pinterpreter->theExports = malloc(sizeof(ExportedFunction) * count + bytes);
			names = (char *) (e + count);
			pinterpreter->exportCount = count;
		}
		for(i = 0; i < code->labelcount; i++) {
			pins = (Instruction *) solid->solidlist[code->labels[i].target];
			// a function starts with its name; the other labels have none
			if(pins->OpCode != NOOP || strcmp(pins->theToken->theSource, code->labels[i].name))
				continue;
			if(!pass) {
				count++;
				bytes += strlen(code->labels[i].name) + 1;
				continue;
			}
			pins->entry = 1;
			e->name = strcpy(names, code->labels[i].name);
			names += strlen(names) + 1;
			e++->entry = (Instruction **) &(solid->solidlist[code->labels[i].target]);
		}
	}
}

static Instruction **find_import(Interpreter * pinterpreter, const char *name) {
	Interpreter *import;
	Node *node;
	int i;
	for(node = pinterpreter->theImportList.first; node; node = node->next) {
		import = &((ImportNode *) node->value)->interpreter;
		for(i = 0; i < import->exportCount; i++)
			if(!strcmp(import->theExports[i].name, name))
				return import->theExports[i].entry;
	}
	return NULL;
}

/* GNW: does it do nothing once compiled? A constant does when nobody keeps a
   copy of it to change: the others read it where share_constants() left it. */
#define ISEMPTY(x) (((x)->OpCode == NOOP && !(x)->entry) || (x)->OpCode == PUSH || (x)->OpCode == POP || (x)->OpCode == CLEAN \
		    || (ISCONST(x) && !(x)->theVal2))

/* a constant that moved: ptrVal says where */
#define VT_MOVED ((VARTYPE) 0x56)

static ScriptVariant *moved(ScriptVariant * var) {
	while(var && var->vt == VT_MOVED)
		var = (ScriptVariant *) var->ptrVal;
	return var;
}

static int same_constant(ScriptVariant * a, ScriptVariant * b) {
	if(a->vt != b->vt)
		return 0;
	if(a->vt == VT_INTEGER)
		return a->lVal == b->lVal;
	if(a->vt == VT_DECIMAL)
		return !memcmp(&a->dblVal, &b->dblVal, sizeof(a->dblVal));
	return a->vt == VT_STR && !strcmp(StrCache_Get(a->strVal), StrCache_Get(b->strVal));
}

static unsigned constant_hash(ScriptVariant * var) {
	const char *c;
	unsigned h = var->vt;
	double d;
	if(var->vt == VT_INTEGER)
		h += (unsigned) var->lVal;
	else if(var->vt == VT_DECIMAL) {
		d = var->dblVal * 16;
		h += (unsigned) (d > -1e9 && d < 1e9 ? (int) d : 0);
	} else if(var->vt == VT_STR)
		for(c = StrCache_Get(var->strVal); *c; c++)
			h = h * 31 + (unsigned char) *c;
	return h % 64;
}

/* the refs of an instruction to values that moved */
static void follow_refs(Instruction * pins) {
	SolidList *params;
	int i;
	if(ISCONST(pins) || Instruction_IsPlain(pins) || pins->OpCode == NOOP)
		return;
	if(Instruction_Used(pins) > offsetof(Instruction, theRef))
		pins->theRef = moved(pins->theRef);
	switch (pins->OpCode) {
		case CALL:
			if((params = pins->theSolidListOfRefList))
				for(i = 0; i < params->size; i++)
					params->solidlist[i] = moved((ScriptVariant *) params->solidlist[i]);
			break;
		case JUMP:
		case JUMPR:
		case Branch_FALSE:
		case Branch_TRUE:
			break;
		default:
			if(Instruction_Used(pins) > offsetof(Instruction, theRef2))
				pins->theRef2 = moved(pins->theRef2);
			break;
	}
}

/* puts the constants nobody changes in one array, each once */
static void share_constants(Interpreter * pinterpreter) {
	SolidList *solid = pinterpreter->theSolidListOfInstructionList;
	Instruction *pins;
	ScriptVariant *var, *all;
	struct bucket {
		struct bucket *next;
		ScriptVariant *var;
	} *buckets[64], *b;
	int i, count = 0;
	unsigned h;

	if(pinterpreter->theConstants)
		return;
	memset(buckets, 0, sizeof(buckets));
	for(i = 0; i < solid->size; i++) {
		pins = (Instruction *) solid->solidlist[i];
		if(!ISCONST(pins) || pins->theVal2)
			continue;
		var = pins->theVal;
		h = constant_hash(var);
		for(b = buckets[h]; b && !same_constant(b->var, var); b = b->next) ;
		if(b) {
			ScriptVariant_Clear(var);
			var->vt = VT_MOVED;
			var->ptrVal = b->var;
			continue;
		}
		b = malloc(sizeof(*b));
		b->var = var;
		b->next = buckets[h];
		buckets[h] = b;
		count++;
	}
	if(!count)
		return;
	all = pinterpreter->theConstants = malloc(sizeof(ScriptVariant) * count);
	pinterpreter->constantCount = count;
	count = 0;
	for(h = 0; h < 64; h++)
		while((b = buckets[h])) {
			buckets[h] = b->next;
			all[count] = *b->var;	// a string goes with it
			b->var->vt = VT_MOVED;
			b->var->ptrVal = &all[count++];
			free(b);
		}
	for(i = 0; i < solid->size; i++) {
		pins = (Instruction *) solid->solidlist[i];
		follow_refs(pins);
	}
	for(i = 0; i < solid->size; i++) {
		pins = (Instruction *) solid->solidlist[i];
		if(ISCONST(pins) && pins->theVal && pins->theVal->vt == VT_MOVED) {
			free(pins->theVal);
			pins->theVal = NULL;
		}
	}
}

static void pack_value(ScriptVariant * var, ScriptVariant * place) {
	*place = *var;		// a string goes with it
	var->vt = VT_MOVED;
	var->ptrVal = place;
}

static size_t packed_bytes(Instruction * pins) {
	size_t bytes = Instruction_Used(pins);
	if(pins->theVal)
		bytes += sizeof(ScriptVariant);
	if(ISCONST(pins) && pins->theVal2)
		bytes += sizeof(ScriptVariant);
	return (bytes + sizeof(void *) - 1) & ~(sizeof(void *) - 1);
}

static ScriptVariant *drop_moved(ScriptVariant * var) {
	ScriptVariant *place = moved(var);
	free(var);
	return place;
}

/* thousands of blocks of 24 and 16 bytes become a few of 1 KB: no headers, and
   nothing kept for the fields that an instruction does not use */
static void pack_code(Interpreter * pinterpreter) {
	SolidList *solid = pinterpreter->theSolidListOfInstructionList;
	Instruction *pins, *to;
	ScriptVariant *value;
	CodeBlock *block, **last = &(pinterpreter->theBlocks);
	size_t bytes;
	char *at = NULL, *end = NULL;
	int i, j;

	if(pinterpreter->theBlocks)
		return;		// already done
	for(i = 0; i < solid->size; i++) {
		pins = (Instruction *) solid->solidlist[i];
		if(Instruction_IsPlain(pins))
			continue;
		if(at == end) {	// a block for this one and those that fit behind it
			bytes = packed_bytes(pins);
			for(j = i + 1; j < solid->size; j++) {
				to = (Instruction *) solid->solidlist[j];
				if(Instruction_IsPlain(to))
					continue;
				if(bytes + packed_bytes(to) > BLOCK_BYTES)
					break;
				bytes += packed_bytes(to);
			}
			block = *last = malloc(sizeof(CodeBlock) + bytes);
			block->next = NULL;
			last = &(block->next);
			at = (char *) (block + 1);
			end = at + bytes;
		}
		bytes = packed_bytes(pins);
		to = (Instruction *) at;
		at += bytes;
		memcpy(to, pins, Instruction_Used(pins));
		to->packed = 1;
		// the old places say where the values went, until all have been told
		value = (ScriptVariant *) ((char *) to + Instruction_Used(pins));
		if(to->theVal)
			pack_value(to->theVal, value++);
		if(ISCONST(to) && to->theVal2)
			pack_value(to->theVal2, value);
		free(pins);
		solid->solidlist[i] = to;
	}
	for(i = 0; i < solid->size; i++)
		follow_refs((Instruction *) solid->solidlist[i]);
	for(i = 0; i < solid->size; i++) {
		pins = (Instruction *) solid->solidlist[i];
		if(Instruction_IsPlain(pins))
			continue;
		if(pins->theVal)
			pins->theVal = drop_moved(pins->theVal);
		if(ISCONST(pins) && pins->theVal2)
			pins->theVal2 = drop_moved(pins->theVal2);
	}
}

/* leaves out the instructions that do nothing: more than half of a script.
   Once the engine has translated the names in the constants. */
void Interpreter_Finish(Interpreter * pinterpreter) {
	SolidList *old = pinterpreter->theSolidListOfInstructionList, *solid;
	Instruction *pins, **from;
	int i, count = 0, *place;	// place[i]: where the first one kept from i on goes

	if(!old)
		return;
	share_constants(pinterpreter);
	from = (Instruction **) old->solidlist;
	place = malloc(sizeof(int) * (old->size + 1));
	for(i = 0; i < old->size; i++) {
		place[i] = count;
		if(!ISEMPTY(from[i]))
			count++;
	}
	place[i] = count;
	solid = malloc(sizeof(SolidList) + sizeof(void *) * (count + 1));
	solid->solidlist = (void **) (solid + 1);
	solid->size = count;
	solid->index = 0;
	for(i = 0; i < old->size; i++) {
		pins = from[i];
		if(ISEMPTY(pins)) {
			Instruction_Free(pins);
			continue;
		}
		solid->solidlist[place[i]] = pins;
		switch (pins->OpCode) {
			case CALL:	// goes on at its target, unless it is in an import
				if(pins->ptheJumpTarget >= from && pins->ptheJumpTarget < from + old->size)
					pins->ptheJumpTarget =
					    (Instruction **) solid->solidlist + place[pins->ptheJumpTarget - from];
				break;
			case JUMP:
			case JUMPR:
			case Branch_FALSE:
			case Branch_TRUE:	// go on at the one after their target
				pins->ptheJumpTarget =
				    (Instruction **) solid->solidlist + place[pins->ptheJumpTarget - from + 1] - 1;
				break;
			default:
				break;
		}
	}
	if(pinterpreter->pMainEntry)
		pinterpreter->pMainEntry = (Instruction **) solid->solidlist + place[pinterpreter->pMainEntry - from];
	for(i = 0; i < pinterpreter->exportCount; i++) {
		pinterpreter->theExports[i].entry =
		    (Instruction **) solid->solidlist + place[pinterpreter->theExports[i].entry - from];
		from = pinterpreter->theExports[i].entry;
		for(count = 1; from[count - 1]->OpCode != RET; count++) ;
		(*from)->size = count;
		from = (Instruction **) old->solidlist;
	}
	free(place);
	freeSolidList(old);
	pinterpreter->theSolidListOfInstructionList = solid;
	pack_code(pinterpreter);
}

s32 Interpreter_CompileInstructions(Interpreter * pinterpreter) {
	labeltable_t labels;
	ParsedCode *code;
	SolidList *solid, *params;
	int i, j, size;
	Instruction *pInstruction = NULL;
	Token *pToken;
	Symbol *pSymbol = NULL;
	const char* pLabel = NULL;
	ScriptVariant *pSVar1 = NULL;
	ScriptVariant *pSVar2 = NULL;
	ScriptVariant *pRetVal = NULL;
	ImportNode *pImport = NULL;
	s32 hr = S_OK;

	// Import any scripts named in #import directives (parsed by the preprocessor)
	size = pinterpreter->theContext.imports.size;
	List_Reset(&(pinterpreter->theContext.imports));
	for(i = 0; i < size; i++) {
		pLabel = List_GetName(&(pinterpreter->theContext.imports));
		pImport = ImportCache_Retrieve(pLabel);
		if(pImport == NULL)
			return E_FAIL;	// ImportCache should print out the error message
		List_InsertAfter(&(pinterpreter->theImportList), pImport, (char *) pLabel);
		List_GotoNext(&(pinterpreter->theContext.imports));
	}

	// We are done appending to the script at this point, so free the preprocessor context
	pp_context_destroy(&(pinterpreter->theContext));

	// a solid list can be referenced by index
	pinterpreter->pMainEntry = NULL;
	if(!pinterpreter->theParser)
		return hr;	// nothing was parsed
	code = &(pinterpreter->theParser->code);
	solid = pinterpreter->theSolidListOfInstructionList = malloc(sizeof(SolidList));
	solid->solidlist = (void **) code->code;
	size = solid->size = code->size;
	solid->index = 0;
	code->code = NULL;	// now the solid list's
	code->size = code->room = 0;
	hash_labels(&labels, code);
	pinterpreter->pMainEntry = find_label(&labels, solid, "main");
	if(pinterpreter->isImport)
		export_functions(pinterpreter, code, solid);
	for(i = 0; i < size; i++) {
		pInstruction = (Instruction *) solid->solidlist[i];
		// what it was parsed from leaves its place to what it is compiled to
		pToken = pInstruction->theToken;
		pLabel = pInstruction->Label;
		if(!Instruction_IsPlain(pInstruction)) {
			pInstruction->theToken = NULL;
			pInstruction->Label = NULL;
			pInstruction->compiled = 1;
		}
		//The OpCode will tell us what operation to perform.
		switch (pInstruction->OpCode) {
				//Push a constant string
			case CONSTSTR:
				//Push a constant double
			case CONSTDBL:
				//Push a constant integer
			case CONSTINT:
				//convert to constant first
				Instruction_ConvertConstant(pInstruction, pToken, pLabel);
				Stack_Push(&(pinterpreter->theDataStack), (void *) pInstruction);
				break;

				//Load a value into the data stack
			case LOAD:
				hr = Interpreter_GetValueByRef(pinterpreter, pToken->theSource,
							       &(pInstruction->theRef));
				// cache value
				Instruction_NewData(pInstruction);
				//push the value, not ref
				Stack_Push(&(pinterpreter->theDataStack), (void *) pInstruction);
				break;

				//Save a value from the data stack
			case SAVE:
				pSVar2 = value_of(Stack_Top(&(pinterpreter->theDataStack)));
				Stack_Pop(&(pinterpreter->theDataStack));
				hr = Interpreter_GetValueByRef(pinterpreter, pToken->theSource,
							       &(pInstruction->theRef));
				pInstruction->theRef2 = pSVar2;
				break;

				//use the UNARYOP macro to do an AutoIncrement
			case INC:
				//use the UNARYOP macro to do an AutoDecrement
			case DEC:
				//use the UNARYOP macro to do a unary plus
			case POS:
				//use the UNARYOP macro to do a unary minus
			case NEG:
				//use the UNARYOP macro to do a logical not
			case NOT:
				COMPILEUNARYOP;
				break;

				//Use the BINARYOP macro to do a multipy
			case MUL:
				//Use the BINARYOP macro to do a divide
			case DIV:
				//Use the BINARYOP macro to do a mod
			case MOD:
				//Use the BINARYOP macro to do an add
			case ADD:
				//Use the BINARYOP macro to do a subtract
			case SUB:
				//Use the BINARYOP macro to do a greater than- equal
			case GE:
				//Use the BINARYOP macro to do a less than- equal
			case LE:
				//Use the BINARYOP macro to do a less than
			case LT:
				//Use the BINARYOP macro to do a greater than
			case GT:
				//Use the BINARYOP macro to do an equality
			case EQ:
				//Use the BINARYOP macro to do a not-equal
			case NE:
				//Use the BINARYOP macro to do a logical OR
			case OR:
				//Use the BINARYOP macro to do a logical AND
			case AND:
				COMPILEBINARYOP;
				break;

				//Create a new CSymbol and add it to the symbol table
			case DATA:

				//Create a new CSymbol and add it to the symbol table
			case PARAM:
				Instruction_NewData(pInstruction);	//cache the the new variant
				pSymbol = (Symbol *) malloc(sizeof(Symbol));
				Symbol_Init(pSymbol, pToken->theSource, 0, NULL, pInstruction);
				StackedSymbolTable_AddSymbol(&(pinterpreter->theSymbolTable), pSymbol);
				break;

				//Call the specified method, and pass in a ScriptVariant* to receive the
				//return value.  If it's not NULL, then push it onto the data stack.
			case CALL:
				//cache the jump target
				pInstruction->ptheJumpTarget = find_label(&labels, solid, pToken->theSource);
				if(!pInstruction->ptheJumpTarget)
					pInstruction->ptheJumpTarget = find_import(pinterpreter, pToken->theSource);
				if(!pInstruction->ptheJumpTarget) {
					if(List_FindByName(pinterpreter->ptheFunctionList, pToken->theSource))
						pInstruction->functionRef =
						    (SCRIPTFUNCTION) List_Retrieve(pinterpreter->ptheFunctionList);
					else	// can't find the jump target
						hr = E_FAIL;
				}
				//cache the paramCount
				pSVar1 = value_of(Stack_Top(&(pinterpreter->theDataStack)));
				Stack_Pop(&(pinterpreter->theDataStack));
				pInstruction->theRef = pSVar1;
				//cache parameter list
				if(pSVar1->lVal > 0) {
					params = malloc(sizeof(SolidList) + sizeof(void *) * pSVar1->lVal);
					params->solidlist = (void **) (params + 1);
					params->size = pSVar1->lVal;
					params->index = 0;
					for(j = 0; j < pSVar1->lVal; j++) {
						params->solidlist[j] = value_of(Stack_Top(&(pinterpreter->theDataStack)));
						Stack_Pop(&(pinterpreter->theDataStack));
					}
					pInstruction->theSolidListOfRefList = params;
				}
				//cache the return value
				Instruction_NewData(pInstruction);
				if(i + 1 >= size || ((Instruction *) solid->solidlist[i + 1])->OpCode != CLEAN)
					Stack_Push(&(pinterpreter->theDataStack), (void *) pInstruction);
				break;

				//Jump to the specified label
			case JUMP:
				//cache the jump target
				pInstruction->ptheJumpTarget = find_label(&labels, solid, pLabel);
				if(!pInstruction->ptheJumpTarget)
					hr = E_FAIL;
				break;

				//Jump to the end of function, infact it is return
			case JUMPR:
				pSVar1 = value_of(Stack_Top(&(pinterpreter->theDataStack)));
				Stack_Pop(&(pinterpreter->theDataStack));
				// cache the return value
				pInstruction->theRef = pSVar1;
				//cache the jump target
				pInstruction->ptheJumpTarget = find_label(&labels, solid, pLabel);
				if(!pInstruction->ptheJumpTarget)
					hr = E_FAIL;
				break;

				//Jump if the top ScriptVariant resolves to false
			case Branch_FALSE:
				//Jump if the top ScriptVariant resolves to true
			case Branch_TRUE:
				//cache the reference target
				pSVar1 = value_of(Stack_Top(&(pinterpreter->theDataStack)));
				pInstruction->theRef = pSVar1;
				Stack_Pop(&(pinterpreter->theDataStack));
				//cache the jump target
				pInstruction->ptheJumpTarget = find_label(&labels, solid, pLabel);
				if(!pInstruction->ptheJumpTarget)
					hr = E_FAIL;
				break;

				//Set the m_bCallCompleted flag to true so we know to stop evalutating
				//instructions
			case RET:
				break;

				//Make sure the argument count on the top of the stack matches the
				//number of arguments we have
			case CHECKARG:
				//cache the argument count
				Instruction_ConvertConstant(pInstruction, pToken, pLabel);
				break;

				//This instructs the interpreter to clean one value off the stack.
			case CLEAN:
				Stack_Pop(&(pinterpreter->theDataStack));
				break;

				//This OpCode denotes an error in the instruction list
			case ERR:
				hr = E_FAIL;
				break;

				//This is a placeholder.  Don't do anything.
			case NOOP:
				break;

				//This instructs the interpreter to push a symbol scope.
			case PUSH:
				StackedSymbolTable_PushScope(&(pinterpreter->theSymbolTable), NULL);
				break;

				//This instructs the interpreter to pop a symbol scope
			case POP:
				StackedSymbolTable_PopScope(&(pinterpreter->theSymbolTable));
				break;

				//Ignore IMMEDIATE and DEFFERRED instructions, since they are only used
				//to mark immediate code.
			case IMMEDIATE:
				pinterpreter->bHasImmediateCode = TRUE;
				break;
			case DEFERRED:
				break;

				//If we hit the default, then we got an unrecognized instruction
			default:
				hr = E_FAIL;

				//Report an error
				//HandleRuntimeError( pInstruction, INVALID_INSTRUCTION, this );
				break;
		}
		// if we fail, go back to normal, clear up the compile productions
		if(FAILED(hr)) {
			printf("\nScript compile error in '%s': %s line %d, column %d\n",
			       pinterpreter->theSymbolTable.name, pToken->theSource,
			       pToken->theTextPosition.row, pToken->theTextPosition.col);
			pinterpreter->pMainEntry = NULL;
			break;
		}
	}

	free_parser(pinterpreter);	// with the texts
	StackedSymbolTable_Clear(&(pinterpreter->theSymbolTable));
	List_Clear(&(pinterpreter->theDataStack));
	List_Clear(&(pinterpreter->theLabelStack));

	return hr;
}


/******************************************************************************
*  EvalInstruction -- This method evaluates a single byte-code instruction.
*  Parameters: none
*  Returns: S_OK
*           E_FAIL
******************************************************************************/
s32 Interpreter_EvalInstruction(Interpreter * pinterpreter) {
	s32 hr = S_OK;
	Instruction *pInstruction = NULL;
	Instruction *currentCall;
	Instruction *returnEntry;
	SolidList *params;

	//Retrieve the current instruction from the list
	pInstruction = *((Instruction **) pinterpreter->pCurrentInstruction);

	if(pInstruction) {

		//The OpCode will tell us what operation to perform.
		switch (pInstruction->OpCode) {
				//Push a constant string
			case CONSTSTR:
				//Push a constant double
			case CONSTDBL:
				//Push a constant integer
			case CONSTINT:
				if(pInstruction->theVal2)
					ScriptVariant_Copy(pInstruction->theVal2, pInstruction->theVal);
				break;

				//Load a value into the data stack
			case LOAD:
				ScriptVariant_Copy(pInstruction->theVal, pInstruction->theRef);
				break;

				//Save a value from the data stack
			case SAVE:
				ScriptVariant_Copy(pInstruction->theRef, pInstruction->theRef2);
				break;

				//use the UNARYOP macro to do an AutoIncrement
			case INC:
				UNARYOP(ScriptVariant_Inc_Op);
				break;

				//use the UNARYOP macro to do an AutoDecrement
			case DEC:
				UNARYOP(ScriptVariant_Dec_Op);
				break;

				//use the UNARYOP macro to do a unary plus
			case POS:
				UNARYOP(ScriptVariant_Pos);
				break;

				//use the UNARYOP macro to do a unary minus
			case NEG:
				UNARYOP(ScriptVariant_Neg);
				break;

				//use the UNARYOP macro to do a logical not
			case NOT:
				UNARYOP(ScriptVariant_Boolean_Not);
				break;

				//Use the BINARYOP macro to do a multipy
			case MUL:
				BINARYOP(ScriptVariant_Mul);
				break;

				//Use the BINARYOP macro to do a divide
			case DIV:
				BINARYOP(ScriptVariant_Div);
				break;

				//Use the BINARYOP macro to do a mod
			case MOD:
				BINARYOP(ScriptVariant_Mod);
				break;

				//Use the BINARYOP macro to do an add
			case ADD:
				BINARYOP(ScriptVariant_Add);
				break;

				//Use the BINARYOP macro to do a subtract
			case SUB:
				BINARYOP(ScriptVariant_Sub);
				break;

				//Use the BINARYOP macro to do a greater than- equal
			case GE:
				BINARYOP(ScriptVariant_Ge);
				break;

				//Use the BINARYOP macro to do a less than- equal
			case LE:
				BINARYOP(ScriptVariant_Le);
				break;

				//Use the BINARYOP macro to do a less than
			case LT:
				BINARYOP(ScriptVariant_Lt);
				break;

				//Use the BINARYOP macro to do a greater than
			case GT:
				BINARYOP(ScriptVariant_Gt);
				break;

				//Use the BINARYOP macro to do an equality
			case EQ:
				BINARYOP(ScriptVariant_Eq);
				break;

				//Use the BINARYOP macro to do a not-equal
			case NE:
				BINARYOP(ScriptVariant_Ne);
				break;

				//Use the BINARYOP macro to do a logical OR
			case OR:
				BINARYOP(ScriptVariant_Or);
				break;

				//Use the BINARYOP macro to do a logical AND
			case AND:
				BINARYOP(ScriptVariant_And);
				break;

				//Create a new CSymbol and add it to the symbol table
			case DATA:
				//again, we dont have to define anything if compiled
				break;

				//Create a new CSymbol from a value on the stack and add it to the
				//symbol table.
			case PARAM:
				if(pinterpreter->pCurrentCall) {
					//copy value from the cached parameter
					currentCall = *(pinterpreter->pCurrentCall);
					params = currentCall->theSolidListOfRefList;
					if(params && params->index < params->size)
						ScriptVariant_Copy(pInstruction->theVal,
								   (ScriptVariant *) params->solidlist[params->index++]);
					else
						hr = E_FAIL;
				} else
					hr = E_FAIL;
				//else
				//HandleRuntimeError( pInstruction, STACK_FAILURE, this );

				break;

				//Call the specified method, and pass in a ScriptVariant* to receive the
				//return value.  If it's not NULL, then push it onto the data stack.
			case CALL:
				if(pInstruction->theSolidListOfRefList)
					pInstruction->theSolidListOfRefList->index = 0;
				hr = Interpreter_Call(pinterpreter);
				//Reset the m_bCallCompleted flag back to false
				pinterpreter->bCallCompleted = FALSE;
				break;

				// return
			case JUMPR:
				pinterpreter->pReturnEntry = pinterpreter->pCurrentInstruction;
				if(pInstruction->ptheJumpTarget == NULL)
					hr = E_FAIL;
				else
					pinterpreter->pCurrentInstruction = pInstruction->ptheJumpTarget;
				break;

				//Jump to the specified label
			case JUMP:
				if(pInstruction->ptheJumpTarget == NULL)
					hr = E_FAIL;
				else
					pinterpreter->pCurrentInstruction = pInstruction->ptheJumpTarget;
				break;

				//Jump if the top ScriptVariant resolves to false
			case Branch_FALSE:
				if(!ScriptVariant_IsTrue(pInstruction->theRef)) {
					if(pInstruction->ptheJumpTarget == NULL)
						hr = E_FAIL;
					else
						pinterpreter->pCurrentInstruction = pInstruction->ptheJumpTarget;
				}
				break;

				//Jump if the top ScriptVariant resolves to true
			case Branch_TRUE:
				if(ScriptVariant_IsTrue(pInstruction->theRef)) {
					if(pInstruction->ptheJumpTarget == NULL)
						hr = E_FAIL;
					else
						pinterpreter->pCurrentInstruction = pInstruction->ptheJumpTarget;
				}
				break;

				//Set the m_bCallCompleted flag to true so we know to stop evalutating
				//instructions
			case RET:
				if(pinterpreter->pReturnEntry) {
					returnEntry = *(pinterpreter->pReturnEntry);
					if(returnEntry->theRef && pinterpreter->pCurrentCall) {
						currentCall = *(pinterpreter->pCurrentCall);
						ScriptVariant_Copy(currentCall->theVal, returnEntry->theRef);
					}
				}
				pinterpreter->pReturnEntry = NULL;
				pinterpreter->bCallCompleted = TRUE;
				break;

				//Make sure the argument count on the top of the stack matches the
				//number of arguments we have
			case CHECKARG:
				if(pinterpreter->pCurrentCall) {
					currentCall = *(pinterpreter->pCurrentCall);
					if(pInstruction->theVal->lVal != currentCall->theRef->lVal) {
						printf
						    ("Runtime error: argument count(%d) doesn't match, check your function calls.\n",
						     (int) pInstruction->theVal->lVal);
						hr = E_FAIL;
					}
				}
				break;

				//This instructs the interpreter to clean one value off the stack.
			case CLEAN:
				break;

				//This OpCode denotes an error in the instruction list
			case ERR:
				hr = E_FAIL;
				break;

				//This is a placeholder.  Don't do anything.
			case NOOP:
				break;

				//This instructs the interpreter to push a symbol scope.
			case PUSH:
				break;

				//This instructs the interpreter to pop a symbol scope
			case POP:
				break;

				//Ignore IMMEDIATE and DEFFERRED instructions, since they are only used
				//to mark immediate code.
			case IMMEDIATE:
			case DEFERRED:
				break;

				//If we hit the default, then we got an unrecognized instruction
			default:
				hr = E_FAIL;

				//Report an error
				//HandleRuntimeError( pInstruction, INVALID_INSTRUCTION, this );
				break;
		}
		if(hr == E_FAIL) {
			printf("\nOpCode: %d\n", pInstruction->OpCode);
		}
		//Increment the instruction list
		pinterpreter->pCurrentInstruction++;
	}
	//return the result of this token evaluation
	return hr;
}

#ifndef COMPILED_SCRIPT
/******************************************************************************
*  OutputPCode -- This method creates a new text file called <fileName>.txt
*                 that contains a pseudo-assembly representation of the PCode
*                 stored in this CInterpreter object.  The file cannot be read
*                 back into the interpreter.  It is created for debugging
*                 purposes only.
*  Parameters: fileName -- an const char* containing the name of the file to
*                          store the pseudo-assembly code in.  An const char* is
*                          used for consistency with the rest of the engine.
*  Returns: none
******************************************************************************/
void Interpreter_OutputPCode(Interpreter * pinterpreter, const char* fileName) {
	FILE *instStream = NULL;
	Instruction *pInstruction = NULL;
	const char* pLabel = NULL;
	const char* pStr;
	int i, size;
	//Declare and initialize some string buffers.
	char *buffer = (char *) malloc(256);

	//If the fileName is "", then substitute "Main".
	if(!strcmp(fileName, ""))
		strcpy(buffer, "Main");
	else
		strcpy(buffer, fileName);

	//Add ".txt" to the end of the names so the files get created right
	strcat(buffer, ".txt");

	//Open an output stream for the productions enumeration.
	instStream = fopen(buffer, "w");
	if(!instStream)
		return;

	//Iterate through the list of instructions
	FOREACH(pinterpreter->theInstructionList,
		//Get the next CInstruction
		pInstruction = (Instruction *) List_Retrieve(&(pinterpreter->theInstructionList));
		//Re-initialize the buffers
		memset(buffer, 0, 256);
		//If this instruction has a label, then get it and write it to the output
		//buffer
		pLabel = List_GetName(&(pinterpreter->theInstructionList)); if(pLabel != NULL)
		strcpy(buffer, pLabel); strcat(buffer, "\t");
		//Get the pseudo-assembly representation of the CInstruction and concat
		//it onto the output buffer
		pStr = (char *) malloc(256); Instruction_ToString(pInstruction, (char *) pStr); strcat(buffer, pStr);
		//donot forget to delete it
		free((void *) pStr); strcat(buffer, "\n");
		//Write the output buffer to the output stream
		fprintf(instStream, buffer);) ;
	//Close the output stream
	fclose(instStream);
	free(buffer);
}
#endif

/******************************************************************************
*  Reset -- This method resets the interpreter.
*  Parameters: none
*  Returns: none
******************************************************************************/
void Interpreter_Reset(Interpreter * pinterpreter) {
	pinterpreter->pCurrentCall = NULL;
	pinterpreter->pReturnEntry = NULL;
	pinterpreter->pCurrentInstruction = NULL;
	//Reset the main flag
	pinterpreter->bMainCompleted = FALSE;
}

/******************************************************************************
*  ClearImports -- This method frees all of the #import references in the
*                  interpreter.
*  Parameters: none
*  Returns: none
******************************************************************************/
void Interpreter_ClearImports(Interpreter * pinterpreter) {
	List_Reset(&(pinterpreter->theImportList));
	while(pinterpreter->theImportList.size) {
#ifdef VERBOSE
		printf("Releasing import: %s\n", List_GetName(&(pinterpreter->theImportList)));
#endif
		ImportCache_Release(List_Retrieve(&(pinterpreter->theImportList)));
		List_Remove(&(pinterpreter->theImportList));
	}
	List_Clear(&(pinterpreter->theImportList));
}
