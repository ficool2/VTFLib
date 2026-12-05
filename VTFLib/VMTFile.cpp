/*
 * VTFLib
 * Copyright (C) 2005-2010 Neil Jedrzejewski & Ryan Gregg

 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later
 * version.
 */

#include "VTFLib.h"
#include "VMTFile.h"

#include <ctype.h>

using namespace VTFLib;
using namespace VTFLib::Nodes;

CVMTFile::CVMTFile()
{
	this->Root = 0;
	this->ParseErrorLine = 0;
	this->ParseMode = PARSE_MODE_LOOSE;
}

CVMTFile::CVMTFile(const CVMTFile &VMTFile)
{
	this->ParseErrorLine = VMTFile.ParseErrorLine;
	this->ParseMode = VMTFile.ParseMode;
	this->Procs = VMTFile.Procs;

	if(VMTFile.Root == 0)
	{
		this->Root = 0;
	}
	else
	{
		this->Root = new CVMTGroupNode(*VMTFile.Root);
	}
}

CVMTFile::~CVMTFile()
{
	delete this->Root;
}

const vlChar *CVMTFile::GetLastError() const
{
	return this->Error.Get();
}

VMTParseMode CVMTFile::GetParseMode() const
{
	return this->ParseMode;
}

vlBool CVMTFile::SetParseMode(VMTParseMode ParseMode)
{
	if(ParseMode < 0 || ParseMode >= PARSE_MODE_COUNT)
	{
		this->Error.Set("Invalid parse mode.");
		return vlFalse;
	}

	this->ParseMode = ParseMode;
	return vlTrue;
}

vlVoid CVMTFile::SetProc(VLProc Proc, vlVoid *pProc)
{
	this->Procs.Set(Proc, pProc);
}

vlVoid *CVMTFile::GetProc(VLProc Proc) const
{
	return this->Procs.Get(Proc);
}

vlBool CVMTFile::Create(const vlChar *cRoot)
{
	delete this->Root;
	this->Root = new CVMTGroupNode(cRoot);

	return vlTrue;
}

vlVoid CVMTFile::Destroy()
{
	delete this->Root;
	this->Root = 0;
}

vlBool CVMTFile::IsLoaded() const
{
	return this->Root != 0;
}

vlBool CVMTFile::Load(const vlChar *cFileName)
{
	IO::Readers::CFileReader Stream(this->Error, cFileName);

	return this->Load(&Stream);
}

vlBool CVMTFile::Load(const vlVoid *lpData, vlUInt uiBufferSize)
{
	IO::Readers::CMemoryReader Stream(this->Error, lpData, uiBufferSize);

	return this->Load(&Stream);
}

vlBool CVMTFile::Load(vlVoid *pUserData)
{
	IO::Readers::CProcReader Stream(this->Error, this->Procs, pUserData);

	return this->Load(&Stream);
}

vlBool CVMTFile::Save(const vlChar *cFileName) const
{
	IO::Writers::CFileWriter Stream(this->Error, cFileName);

	return this->Save(&Stream);
}

vlBool CVMTFile::Save(vlVoid *lpData, vlUInt uiBufferSize, vlUInt &uiSize) const
{
	uiSize = 0;

	IO::Writers::CMemoryWriter MemoryWriter(this->Error, lpData, uiBufferSize);

	vlBool bResult = this->Save(&MemoryWriter);

	uiSize = MemoryWriter.GetStreamSize();

	return bResult;
}

vlBool CVMTFile::Save(vlVoid *pUserData) const
{
	IO::Writers::CProcWriter Stream(this->Error, this->Procs, pUserData);

	return this->Save(&Stream);
}

enum EToken
{
	TOKEN_EOF = 0,			// No more tokens to read.
	TOKEN_NEWLINE,			// Token is a newline (\n).
	TOKEN_WHITESPACE,		// Token is any whitespace other than a newline.
	TOKEN_FORWARD_SLASH,	// Token is a forward slash (/).
	TOKEN_QUOTE,			// Token is a quote (").
	TOKEN_OPEN_BRACE,		// Token is an open brace ({).
	TOKEN_CLOSE_BRACE,		// Token is a close brace (}).
	TOKEN_CHAR,				// Token is a char (any char).  Use GetChar().
	TOKEN_STRING,			// Token is a string.  Use GetString().
	TOKEN_QUOTED_STRING,	
	TOKEN_SPECIAL			// Token is a specified special char.
};

// Stores token information.
class CToken
{
private:
	EToken eToken;
	vlChar cChar;
	vlChar *lpString;

public:
	// Create a normal token.  cChar was the tokenized char.
	CToken(EToken eToken, vlChar cChar = '\0') : eToken(eToken), cChar(cChar), lpString(0)
	{
		assert(eToken != TOKEN_CHAR && eToken != TOKEN_STRING && eToken != TOKEN_QUOTED_STRING);
	}

	// Create a char token.
	CToken(vlChar cChar) : eToken(TOKEN_CHAR), cChar(cChar), lpString(0)
	{

	}

	// Create a string token.
	CToken(vlChar *lpString, vlBool bQuoted) : eToken(bQuoted ? TOKEN_QUOTED_STRING : TOKEN_STRING), cChar('\0'), lpString(0)
	{
		this->lpString = new vlChar[strlen(lpString) + 1];
		strcpy(this->lpString, lpString);
	}

	// Copy a token.
	CToken(const CToken &Token)
	{
		this->eToken = Token.eToken;
		this->cChar = Token.cChar;
		this->lpString = 0;

		if(Token.lpString != 0)
		{
			this->lpString = new vlChar[strlen(Token.lpString) + 1];
			strcpy(this->lpString, Token.lpString);
		}
	}

	~CToken()
	{
		delete []this->lpString;
	}

public:
	// Convert the current token to a special token.
	// We need to do this because the tokenizer reads ahead and doen't
	// know if the requested token will be special until after the fact.
	vlVoid ToSpecial(const vlChar *lpSpecial)
	{
		if(this->eToken == TOKEN_EOF)
		{
			return;
		}

		for(vlChar *pSpecial = const_cast<vlChar *>(lpSpecial); *pSpecial != '\0'; pSpecial++)
		{
			if(this->cChar == *pSpecial)
			{
				this->eToken = TOKEN_SPECIAL;
				return;
			}
		}

		this->eToken = TOKEN_CHAR;
	}

	// Get the token that was read.
	EToken GetToken() const
	{
		return this->eToken;
	}

	// Get the char that was tokenized.  Only works if
	// token is a TOKEN_CHAR or was tokenized by the byte
	// tokenizer.
	const vlChar GetChar() const
	{
		return this->cChar;
	}

	// Get the string that was tokenized.  Only works if
	// token is a TOKEN_STRING.
	const vlChar *GetString() const
	{
		return this->lpString;
	}
};

// Tokenizes single byte tokens.
class CByteTokenizer
{
private:
	vlUInt uiLine;
	vlUInt uiCurrentTokenLine;
	vlUInt uiNextTokenLine;
	IO::Readers::IReader *Reader;

private:
	CToken *CurrentToken;
	CToken *NextToken;

public:
	CByteTokenizer(IO::Readers::IReader *Reader) : uiLine(1), uiCurrentTokenLine(1), uiNextTokenLine(1), Reader(Reader), CurrentToken(0), NextToken(0)
	{
		this->GetNextToken();
	}

	~CByteTokenizer()
	{
		delete this->CurrentToken;
		delete this->NextToken;
	}

private:
	vlVoid GetNextToken(const vlChar *lpSpecial = 0)
	{
		vlChar cChar;

		this->uiNextTokenLine = this->uiLine;

		if(!Reader->Read(cChar))
		{
			this->NextToken = new CToken(TOKEN_EOF);
			return;
		}

		// Keep track of the line number.
		if(cChar == '\n')
		{
			this->uiLine++;
		}

		// If a special char was specified, only return TOKEN_CHAR tokens
		// unless the special char was found in which case return a
		// TOKEN_SPECIAL.
		if(lpSpecial)
		{
			for(vlChar *pSpecial = const_cast<vlChar *>(lpSpecial); *pSpecial != '\0'; pSpecial++)
			{
				if(cChar == *pSpecial)
				{
					this->NextToken = new CToken(TOKEN_SPECIAL, cChar);
					return;
				}
			}

			this->NextToken = new CToken(cChar);
			return;
		}
		
		if(cChar == '\r' || cChar == '\n')
		{
			this->NextToken = new CToken(TOKEN_NEWLINE, cChar);
		}
		else if(isspace(cChar))
		{
			this->NextToken = new CToken(TOKEN_WHITESPACE, cChar);
		}
		else if(cChar == '/')
		{
			this->NextToken = new CToken(TOKEN_FORWARD_SLASH, cChar);
		}
		else if(cChar == '\"')
		{
			this->NextToken = new CToken(TOKEN_QUOTE, cChar);
		}
		else if(cChar == '{')
		{
			this->NextToken = new CToken(TOKEN_OPEN_BRACE, cChar);
		}
		else if(cChar == '}')
		{
			this->NextToken = new CToken(TOKEN_CLOSE_BRACE, cChar);
		}
		else
		{
			this->NextToken = new CToken(cChar);
		}
	}

public:
	// Get the current token and return the next one.
	CToken *Next(const vlChar *lpSpecial = 0)
	{
		delete this->CurrentToken;
		this->CurrentToken = this->NextToken;
		this->NextToken = 0;
		this->uiCurrentTokenLine = this->uiNextTokenLine;

		if(lpSpecial && this->CurrentToken)
		{
			this->CurrentToken->ToSpecial(lpSpecial);
		}

		this->GetNextToken();

		return this->CurrentToken;
	}

	// Get the curret token.
	CToken *Peek()
	{
		return this->NextToken;
	}

	// Get the line the current token starts on.
	vlUInt GetLine()
	{
		return this->uiCurrentTokenLine;
	}
};

// Tokenizes multi byte tokens.
class CTokenizer
{
private:
	CByteTokenizer *ByteTokenizer;

private:
	CToken *CurrentToken;
	CToken *NextToken;
	CToken *PendingToken;

	vlUInt uiCurrentTokenLine;
	vlUInt uiNextTokenLine;

public:
	CTokenizer(CByteTokenizer *ByteTokenizer) : ByteTokenizer(ByteTokenizer), CurrentToken(0), NextToken(0), PendingToken(0), uiCurrentTokenLine(1), uiNextTokenLine(1)
	{

	}

	// This can throw, so it is kept out of the constructor
	vlVoid Prime()
	{
		this->GetNextToken();
	}

	~CTokenizer()
	{
		delete this->CurrentToken;
		delete this->NextToken;
		delete this->PendingToken;
	}

public:
	vlVoid GetNextToken()
	{
		try
		{
			this->GetNextTokenInternal();
		}
		catch(const char *cErrorMessage)
		{
			// The bad token is the one we were reading ahead for
			// so blame it line rather than the line of the last token handed to the parser
			this->uiCurrentTokenLine = this->uiNextTokenLine;
			throw cErrorMessage;
		}
	}

private:
	// Consume the rest of a comment
	CToken *ConsumeComment()
	{
		CToken *Token;

		do
		{
			Token = this->ByteTokenizer->Next("\n");
		} while(Token->GetToken() == TOKEN_CHAR);

		return new CToken(Token->GetToken() == TOKEN_EOF ? TOKEN_EOF : TOKEN_NEWLINE);
	}

	// Read the rest of an unquoted string
	CToken *ReadUnquotedString(vlChar *cBuffer, vlUInt uiIndex)
	{
		while(true)
		{
			CToken *Peek = this->ByteTokenizer->Peek();

			if(Peek->GetToken() == TOKEN_CHAR)
			{
				cBuffer[uiIndex++] = this->ByteTokenizer->Next()->GetChar();
			}
			else if(Peek->GetToken() == TOKEN_FORWARD_SLASH)
			{
				this->ByteTokenizer->Next();

				if(this->ByteTokenizer->Peek()->GetToken() == TOKEN_FORWARD_SLASH)
				{
					// followed by a comment
					this->ByteTokenizer->Next();
					this->PendingToken = this->ConsumeComment();
					break;
				}

				cBuffer[uiIndex++] = '/';
			}
			else
			{
				break;
			}
		}

		cBuffer[uiIndex++] = '\0';

		assert(uiIndex <= 4096);

		return new CToken(cBuffer, vlFalse);
	}

	vlVoid GetNextTokenInternal()
	{
		CToken *Token;

		if(this->PendingToken)
		{
			this->uiNextTokenLine = this->ByteTokenizer->GetLine();
			this->NextToken = this->PendingToken;
			this->PendingToken = 0;
			return;
		}

		Token = this->ByteTokenizer->Next();

		// Consume all whitespace.
		while(Token->GetToken() == TOKEN_WHITESPACE)
		{
			Token = this->ByteTokenizer->Next();
		}

		this->uiNextTokenLine = this->ByteTokenizer->GetLine();

		vlUInt uiIndex = 0;
		vlChar cBuffer[4096];

		switch(Token->GetToken())
		{
		// Comment (these are removed for the parser)
		// or an unquoted string starting with a slash.
		case TOKEN_FORWARD_SLASH:
			if(this->ByteTokenizer->Peek()->GetToken() != TOKEN_FORWARD_SLASH)
			{
				cBuffer[uiIndex++] = Token->GetChar();

				this->NextToken = this->ReadUnquotedString(cBuffer, uiIndex);
				break;
			}

			this->ByteTokenizer->Next();

			this->NextToken = this->ConsumeComment();
			break;
		// Quoted string.
		case TOKEN_QUOTE:
			while(true)
			{
				Token = this->ByteTokenizer->Next("\"");

				if(Token->GetToken() != TOKEN_CHAR)
				{
					break;
				}

				if(Token->GetChar() == '\r' || Token->GetChar() == '\n')
				{
					throw "newline in string";
				}

				cBuffer[uiIndex++] = Token->GetChar();
			}
			cBuffer[uiIndex++] = '\0';

			if(Token->GetToken() != TOKEN_SPECIAL)
			{
				throw "expected closing quote";
			}
			else
			{
				this->NextToken = new CToken(cBuffer, vlTrue);
			}
			break;
		// Unquoted string.
		case TOKEN_CHAR:
			cBuffer[uiIndex++] = Token->GetChar();

			this->NextToken = this->ReadUnquotedString(cBuffer, uiIndex);
			break;
		// Let these byte tokens "pass through".
		case TOKEN_EOF:
		case TOKEN_NEWLINE:
		case TOKEN_OPEN_BRACE:
		case TOKEN_CLOSE_BRACE:
			this->NextToken = new CToken(*Token);
			break;
		// The parser doesn't care about anything else.
		default:
			throw "unexpected token";
			break;
		}
	}

public:
	CToken *Next()
	{
		delete this->CurrentToken;
		this->CurrentToken = this->NextToken;
		this->NextToken = 0;
		this->uiCurrentTokenLine = this->uiNextTokenLine;

		this->GetNextToken();

		return this->CurrentToken;
	}

	CToken *Peek()
	{
		return this->NextToken;
	}

	vlUInt GetLine()
	{
		return this->uiCurrentTokenLine;
	}
};

// Uses multi byte tokenizer to process the file.
class CParser
{
private:
	CTokenizer *Tokenizer;
	VMTParseMode ParseMode;

	// Line to blame for the last error (0 blames the token instead)
	vlUInt uiErrorLine;

public:
	CParser(CTokenizer *Tokenizer, VMTParseMode ParseMode) : Tokenizer(Tokenizer), ParseMode(ParseMode), uiErrorLine(0)
	{

	}

public:
	vlUInt GetErrorLine() const
	{
		return this->uiErrorLine;
	}

	CVMTGroupNode *Parse()
	{
		CToken *Token;
		CVMTGroupNode *Group = 0;

		// Consume all newlines.
		Token = this->Tokenizer->Next();
		while(Token->GetToken() == TOKEN_NEWLINE)
		{
			Token = this->Tokenizer->Next();
		}

		if(Token->GetToken() == TOKEN_STRING || Token->GetToken() == TOKEN_QUOTED_STRING)
		{
			Group = new CVMTGroupNode(Token->GetString());
		}
		else
		{
			throw "expected shader name";
		}

		// We *may* have a group, parse it.
		this->Parse(Group);

		if(this->ParseMode == PARSE_MODE_LOOSE)
		{
			while(vlTrue)
			{
				// Consume all newlines.
				while(this->Tokenizer->Peek()->GetToken() == TOKEN_NEWLINE)
				{
					Token = this->Tokenizer->Next();
				}

				CToken *Peek = this->Tokenizer->Peek();

				if(Peek->GetToken() == TOKEN_EOF)
				{
					break;
				}
				else if(Peek->GetToken() == TOKEN_OPEN_BRACE)
				{
					CVMTGroupNode *NextGroup = 0;
					try
					{
						NextGroup = new CVMTGroupNode("");
						this->Parse(NextGroup);
					}
					catch(const char *cErrorMessage)
					{
						delete NextGroup;
						throw cErrorMessage;
					}
					for(vlUInt i = 0; i < NextGroup->GetNodeCount(); i++)
					{
						Group->AddNode(NextGroup->GetNode(i)->Clone());
					}
					delete NextGroup;
				}
				else
				{
					throw "expected end of file";
				}
			}
		}
		else
		{
			// Consume all newlines.
			Token = this->Tokenizer->Next();
			while(Token->GetToken() == TOKEN_NEWLINE)
			{
				Token = this->Tokenizer->Next();
			}

			if(Token->GetToken() != TOKEN_EOF)
			{
				throw "expected end of file";
			}
		}

		return Group;
	}

private:
	// Prase a group starting at the first brace and ending at the last.
	vlVoid Parse(CVMTGroupNode *Group)
	{
		CToken *Token;

		// Consume all newlines.
		Token = this->Tokenizer->Next();
		while(Token->GetToken() == TOKEN_NEWLINE)
		{
			Token = this->Tokenizer->Next();
		}

		// The first token better be an open brace.
		if(Token->GetToken() != TOKEN_OPEN_BRACE)
		{
			throw "expected open brace";
		}

		const vlUInt uiOpenBraceLine = this->Tokenizer->GetLine();

		// Parse remaining tokens.
		while(true)
		{
			// Consume all newlines.
			Token = this->Tokenizer->Next();
			while(Token->GetToken() == TOKEN_NEWLINE)
			{
				Token = this->Tokenizer->Next();
			}

			// If we have an end brace, we found the end of the group.
			if(Token->GetToken() == TOKEN_CLOSE_BRACE)
			{
				return;
			}

			// Running out of tokens means this group was never closed.
			// Blame the open brace, not the end of the file.
			if(Token->GetToken() == TOKEN_EOF)
			{
				this->uiErrorLine = uiOpenBraceLine;
				throw "group is missing a close brace";
			}

			// If we have a string we could have a pair or nested group.
			if(Token->GetToken() == TOKEN_STRING || Token->GetToken() == TOKEN_QUOTED_STRING)
			{
				CToken *Peek = this->Tokenizer->Peek();
				if(Peek->GetToken() == TOKEN_STRING || Peek->GetToken() == TOKEN_QUOTED_STRING)
				{
					// We have a pair.

					if (Peek->GetToken() == TOKEN_QUOTED_STRING)
					{
						Group->AddStringNode(Token->GetString(), Peek->GetString());

						Token = this->Tokenizer->Next();
					}
					else
					{
						vlChar *cName = new vlChar[strlen(Token->GetString()) + 1];
						strcpy(cName, Token->GetString());

						// Some materials contain properties such as '"$envmaptint" .1 .1 .1', we need to read
						// the .1's as strings and concat them (way to be consistent Valve).
						vlChar cBuffer[4096] = "";
						while(this->Tokenizer->Peek()->GetToken() == TOKEN_STRING)
						{
							Token = this->Tokenizer->Next();

							if(*cBuffer)
							{
								strcat(cBuffer, " ");
							}
							strcat(cBuffer, Token->GetString());
						}

						// match engine behavior
						if(strpbrk(cBuffer, "[]") != 0)
						{
							delete []cName;
							throw "vector and matrix values must be quoted";
						}

						vlInt iTest;
						vlSingle sTest;
						vlChar cTest[4096];

						if(sscanf(cBuffer, "%d%s", &iTest, cTest) == 1)
						{
							// We can interpet the string as an integer, assume it is one.
							Group->AddIntegerNode(cName, iTest);
						}
						else if(sscanf(cBuffer, "%f%s", &sTest, cTest) == 1)
						{
							// We can interpet the string as an single, assume it is one.
							Group->AddSingleNode(cName, sTest);
						}
						else
						{
							// The string must be a string...
							Group->AddStringNode(cName, cBuffer);
						}

						delete []cName;
					}

					vlBool bNeedNewline = Token->GetToken() != TOKEN_QUOTED_STRING;
					if(bNeedNewline)
					{
						EToken Next = this->Tokenizer->Peek()->GetToken();
						if(Next == TOKEN_NEWLINE)
						{
							this->Tokenizer->Next();
						}
						else if(Next != TOKEN_CLOSE_BRACE && Next != TOKEN_EOF)
						{
							throw "expected newline";
						}
					}
				}
				else if(Peek->GetToken() == TOKEN_NEWLINE || Peek->GetToken() == TOKEN_OPEN_BRACE)
				{
					// match engine behavior
					const vlChar cFirst = *Token->GetString();
					if(Peek->GetToken() == TOKEN_OPEN_BRACE && (cFirst == '$' || cFirst == '%'))
					{
						throw "vector and matrix values must be quoted";
					}

					// We have a nested group, parse it.
					this->Parse(Group->AddGroupNode(Token->GetString()));
				}
				else
				{
					throw "expected open brace or attribute value";
				}
			}
			else
			{
				throw "expected close brace or group name or attribute name";
			}
		}
	}
};

//
// Load()
// Parses a .vmt file.  Note, the parser is very loose.  .vmt files vary
// so much in the official resources that it is hard to know what is legal.
//
vlBool CVMTFile::Load(IO::Readers::IReader *Reader)
{
	delete this->Root;
	this->Root = 0;

	if(!Reader->Open())
		return vlFalse;

	CByteTokenizer ByteTokenizer = CByteTokenizer(Reader);
	CTokenizer Tokenizer = CTokenizer(&ByteTokenizer);
	CParser Parser = CParser(&Tokenizer, this->ParseMode);

	this->ParseErrorLine = 0;

	try
	{
		Tokenizer.Prime();
		this->Root = Parser.Parse();
	}
	catch(const char *cErrorMessage)
	{
		vlUInt uiLine = Parser.GetErrorLine();
		if(uiLine == 0)
		{
			uiLine = Tokenizer.GetLine();
		}

		this->ParseErrorLine = uiLine;
		this->Error.SetFormatted("Error parsing material on line %u (%s).", uiLine, cErrorMessage);
	}

	Reader->Close();

	return this->Root != 0;
}

/*vlBool CVMTFile::Load(IO::Readers::IReader *Reader)
{
	delete this->Root;
	this->Root = 0;

	if(!Reader->Open())
		return vlFalse;

	try
	{
		CVMTNode *Node = this->Load(Reader, vlFalse);

		// Make sure we loaded a group.
		if(Node->GetType() == NODE_TYPE_GROUP)
		{
			this->Root = static_cast<CVMTGroupNode *>(Node);
		}
		else
		{
			delete Node;
		}
	}
	catch(...)
	{
		this->Error.Set("Error parsing material.");
	}

	Reader->Close();

	return this->Root != 0;
}*/

// This old load code wasn't "loose" enough and had problems
// with *malformed* .vmt files.  Too bad, it was compact.  This
// could be modified to read the stricter configuration files with
// ease.

//
// Load()
// Reads the next node.  Returns a group node, value node or
// null (if there is nothing to parse).  Throws an exception if
// there is an error parsing the file.
//
/*CVMTNode *CVMTFile::Load(IO::Readers::IReader *Reader, vlBool bInGroup)
{
	vlChar cChar;

	vlUInt uiNameLength, uiValueLength;
	vlChar cNameBuffer[1024], cValueBuffer[1024];

	while(vlTrue)
	{
		if(!Reader->Read(cChar))
		{
			if(bInGroup)	// We are expecting a '}'.
				throw 0;
			else
				return 0;	// We are expecting nothing, we are done.
		}

		if(isspace(cChar))
			continue;

		if(cChar == '\"')	// We have the start of something...
		{
			// Read the string.
			uiNameLength = 0;
			while(vlTrue)
			{
				if(!Reader->Read(cChar))
					throw 0;

				if(cChar == '\"')	// We found the end of the string.
					break;

				cNameBuffer[uiNameLength++] = cChar;
			}
			cNameBuffer[uiNameLength++] = '\0';

			// Find out if we have a group or value.
			while(vlTrue)
			{
				if(!Reader->Read(cChar))
					throw 0;

				if(isspace(cChar))
					continue;

				if(cChar == '{')	// We have a group.
				{
					CVMTGroupNode *Group = new CVMTGroupNode(cNameBuffer);

					try	// Cleanup resources reverse-recursively on error.
					{
						while(vlTrue)
						{
							CVMTNode *Node = this->Load(Reader, vlTrue);
							
							if(Node == 0)
								break;

							// We can do this because we are friends.
							Group->AddNode(Node);
						}
					}
					catch(...)
					{
						delete Group;
						throw 0;
					}

					return Group;
				}
				else if(cChar == '\"')	// We have a string value.
				{
					// Read the value (string).
					uiValueLength = 0;
					while(vlTrue)
					{
						if(!Reader->Read(cChar))
							throw 0;

						if(cChar == '\"')	// We found the end of the string.
							break;

						cValueBuffer[uiValueLength++] = cChar;
					}
					cValueBuffer[uiValueLength++] = '\0';

					return new CVMTStringNode(cNameBuffer, cValueBuffer);
				}
				else if((cChar >= '0' && cChar <= '9') || cChar == '.' || cChar == '+' || cChar == '-')	// We have a numeric value.
				{
					vlBool bInteger = cChar != '.';

					// Read the value (numeric).
					uiValueLength = 0;
					cValueBuffer[uiValueLength++] = cChar;
					while(vlTrue)
					{
						if(!Reader->Read(cChar))
							throw 0;

						if(isspace(cChar))	// We found the end of the number.
							break;

						if(cChar == '.')
						{
							if(bInteger)
								bInteger = vlFalse;
							else
								throw 0;
						}

						if((cChar < '0' || cChar > '9') && cChar != '.')
							throw 0;

						cValueBuffer[uiValueLength++] = cChar;
					}
					cValueBuffer[uiValueLength++] = '\0';

					if(bInteger)
					{
						return new CVMTIntegerNode(cNameBuffer, cValueBuffer);
					}
					else
					{
						return new CVMTSingleNode(cNameBuffer, cValueBuffer);
					}
				}
				else if(cChar == '/')	// We have a comment, scan past it.
				{
					if(!Reader->Read(cChar))
						throw 0;

					if(cChar != '/')
						throw 0;

					while(vlTrue)
					{
						if(!Reader->Read(cChar))
							throw 0;

						if(cChar == '\n')	// We found the end of the comment.
							break;
					}
				}
				else	// We have a problem. ;)
				{
					throw 0;
				}
			}
		}
		else if(cChar == '/')	// We have a comment, scan past it.
		{
			if(!Reader->Read(cChar))
				throw 0;

			if(cChar != '/')
				throw 0;

			while(vlTrue)
			{
				if(!Reader->Read(cChar))
					throw 0;

				if(cChar == '\n')	// We found the end of the comment.
					break;
			}
		}
		else if(cChar == '}' && bInGroup)	// We could have the end of a group (if we are looking for it).
		{
			return 0;
		}
		else	// We have a problem. ;)
		{
			throw 0;
		}
	}
}*/

vlBool CVMTFile::Save(IO::Writers::IWriter *Writer) const
{
	if(this->Root == 0)
	{
		this->Error.Set("No material loaded.");
		return vlFalse;
	}

	if(!Writer->Open())
		return vlFalse;

	this->Save(Writer, this->Root);

	Writer->Close();

	return vlTrue;
}

//
// Indent()
// Indents a line uiLevel tab sapces.
//
vlVoid CVMTFile::Indent(IO::Writers::IWriter *Writer, vlUInt uiLevel) const
{
	for(vlUInt i = 0; i < uiLevel; i++)
	{
		Writer->Write('\t');
	}
}

//
// Save()
// Saves a node to a file.
//
vlVoid CVMTFile::Save(IO::Writers::IWriter *Writer, CVMTNode *Node, vlUInt uiLevel) const
{
	vlChar cBuffer[2048];

	if(Node->GetType() == NODE_TYPE_GROUP)
	{
		CVMTGroupNode *Group = static_cast<CVMTGroupNode *>(Node);

		this->Indent(Writer, uiLevel);
		sprintf(cBuffer, "\"%s\"\r\n", Group->GetName());
		Writer->Write(cBuffer, (vlUInt)strlen(cBuffer));

		this->Indent(Writer, uiLevel);
		sprintf(cBuffer, "{\r\n");
		Writer->Write(cBuffer, (vlUInt)strlen(cBuffer));

		for(vlUInt i = 0; i < Group->GetNodeCount(); i++)
		{
			this->Save(Writer, Group->GetNode(i), uiLevel + 1);
		}

		this->Indent(Writer, uiLevel);
		sprintf(cBuffer, "}\r\n");
		Writer->Write(cBuffer, (vlUInt)strlen(cBuffer));
	}
	else if(Node->GetType() == NODE_TYPE_STRING)
	{
		CVMTStringNode *String = static_cast<CVMTStringNode *>(Node);

		this->Indent(Writer, uiLevel);
		sprintf(cBuffer, "\"%s\" \"%s\"\r\n", String->GetName(), String->GetValue());
		Writer->Write(cBuffer, (vlUInt)strlen(cBuffer));
	}
	else if(Node->GetType() == NODE_TYPE_INTEGER)
	{
		CVMTIntegerNode *Integer = static_cast<CVMTIntegerNode *>(Node);

		this->Indent(Writer, uiLevel);
		sprintf(cBuffer, "\"%s\" %d\r\n", Integer->GetName(), Integer->GetValue());
		Writer->Write(cBuffer, (vlUInt)strlen(cBuffer));
	}
	else if(Node->GetType() == NODE_TYPE_SINGLE)
	{
		CVMTSingleNode *Single = static_cast<CVMTSingleNode *>(Node);

		this->Indent(Writer, uiLevel);
		sprintf(cBuffer, "\"%s\" %f\r\n", Single->GetName(), Single->GetValue());
		Writer->Write(cBuffer, (vlUInt)strlen(cBuffer));
	}
}

CVMTGroupNode *CVMTFile::GetRoot() const
{
	return this->Root;
}

vlUInt CVMTFile::GetParseErrorLine() const
{
	return this->ParseErrorLine;
}