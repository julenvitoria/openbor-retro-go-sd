/*
 * OpenBOR - http://www.LavaLit.com
 * -----------------------------------------------------------------------
 * Licensed under the BSD license, see LICENSE in OpenBOR root for details.
 *
 * Copyright (c) 2004 - 2011 OpenBOR Team
 */

#ifndef INTERPRETER_H
#define INTERPRETER_H
#include "depends.h"
#include "StackedSymbolTable.h"
#include "Instruction.h"
#include "Parser.h"
#include "SolidList.h"

typedef s32(*SCRIPTFUNCTION) (ScriptVariant ** varlist, ScriptVariant ** pretvar, int paramCount);

/* GNW: a function that the scripts importing this one can call */
typedef struct ExportedFunction {
	char *name;
	Instruction **entry;
} ExportedFunction;

typedef struct Interpreter {
	StackedSymbolTable theSymbolTable;
	List *ptheFunctionList;	//external functionlist, to save some memory
	List theImportList;
	List theInstructionList;
	SolidList *theSolidListOfInstructionList;
	List paramList;
	Stack theDataStack;
	Stack theLabelStack;
	Parser *theParser;	// there from the first text parsed until it is compiled
	pp_context theContext;

	Instruction **pCurrentInstruction;
	Instruction **pCurrentCall;
	Instruction **pReturnEntry;
	union {			// we have to use the index before solidifying the instruction list
		Instruction **pMainEntry;
		int mainEntryIndex;
	};
	int bHasImmediateCode;

	ScriptVariant *theConstants;	// GNW: see Interpreter_Finish()
	int constantCount;
	struct CodeBlock *theBlocks;	// the instructions, and the values in them

	bool isImport;			// GNW: set before compiling
	ExportedFunction *theExports;
	int exportCount;

	bool bCallCompleted;
	bool bMainCompleted;
} Interpreter;

void Interpreter_Init(Interpreter * pinterpreter, const char* name, List * pflist);
void Interpreter_Clear(Interpreter * pinterpreter);
s32 Interpreter_ParseText(Interpreter * pinterpreter, char* scriptText, u32 startingLineNumber, const char* path);
s32 Interpreter_PutValue(Interpreter * pinterpreter, const char* variable, ScriptVariant * pValue, int refFlag);
s32 Interpreter_GetValue(Interpreter * pinterpreter, const char* variable, ScriptVariant * pValue);
s32 Interpreter_GetValueByRef(Interpreter * pinterpreter, const char* variable, ScriptVariant ** pValue);
s32 Interpreter_EvaluateImmediate(Interpreter * pinterpreter);
s32 Interpreter_EvaluateCall(Interpreter * pinterpreter);
s32 Interpreter_CompileInstructions(Interpreter * pinterpreter);
void Interpreter_Finish(Interpreter * pinterpreter);
s32 Interpreter_Call(Interpreter * pinterpreter);
s32 Interpreter_EvalInstruction(Interpreter * pinterpreter);
void Interpreter_Reset(Interpreter * pinterpreter);
void Interpreter_ClearImports(Interpreter * pinterpreter);


#endif
