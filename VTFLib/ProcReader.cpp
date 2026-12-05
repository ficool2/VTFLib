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
#include "Proc.h"
#include "ProcReader.h"

using namespace VTFLib;
using namespace VTFLib::IO::Readers;

CProcReader::CProcReader(Diagnostics::CError &Error, const SVLProcs &Procs, vlVoid *pUserData) : Error(Error), Procs(Procs)
{
	this->bOpened = vlFalse;
	this->pUserData = pUserData;
}

CProcReader::~CProcReader()
{
	this->Close();
}

vlBool CProcReader::Opened() const
{
	return this->bOpened;
}

vlBool CProcReader::Open()
{
	this->Close();

	if(this->Procs.pReadOpenProc == 0)
	{
		this->Error.Set("pReadOpenProc not set.");
		return vlFalse;
	}

	if(this->bOpened)
	{
		this->Error.Set("Reader already open.");
		return vlFalse;
	}

	if(!this->Procs.pReadOpenProc(this->pUserData))
	{
		this->Error.Set("Error opening file.");
		return vlFalse;
	}

	this->bOpened = vlTrue;

	return vlTrue;
}

vlVoid CProcReader::Close()
{
	if(this->Procs.pReadCloseProc == 0)
	{
		return;
	}

	if(this->bOpened)
	{
		this->Procs.pReadCloseProc(this->pUserData);
		this->bOpened = vlFalse;
	}
}

vlUInt CProcReader::GetStreamSize() const
{
	if(!this->bOpened)
	{
		return 0;
	}

	if(this->Procs.pReadSizeProc == 0)
	{
		this->Error.Set("pReadSizeProc not set.");
		return 0xffffffff;
	}

	return this->Procs.pReadSizeProc(this->pUserData);
}

vlUInt CProcReader::GetStreamPointer() const
{
	if(!this->bOpened)
	{
		return 0;
	}

	if(this->Procs.pReadTellProc == 0)
	{
		this->Error.Set("pReadTellProc not set.");
		return 0;
	}

	return this->Procs.pReadTellProc(this->pUserData);
}

vlUInt CProcReader::Seek(vlLong lOffset, vlUInt uiMode)
{
	if(!this->bOpened)
	{
		return 0;
	}

	if(this->Procs.pReadSeekProc == 0)
	{
		this->Error.Set("pReadSeekProc not set.");
		return 0;
	}

	return this->Procs.pReadSeekProc(lOffset, (VLSeekMode)uiMode, this->pUserData);
}

vlBool CProcReader::Read(vlChar &cChar)
{
	if(!this->bOpened)
	{
		return vlFalse;
	}

	if(this->Procs.pReadReadProc == 0)
	{
		this->Error.Set("pReadReadProc not set.");
		return vlFalse;
	}

	vlUInt uiBytesRead = this->Procs.pReadReadProc(&cChar, 1, this->pUserData);

	if(uiBytesRead == 0)
	{
		this->Error.Set("pReadReadProc() failed.");
	}

	return uiBytesRead == 1;
}

vlUInt CProcReader::Read(vlVoid *vData, vlUInt uiBytes)
{
	if(!this->bOpened)
	{
		return 0;
	}

	if(this->Procs.pReadReadProc == 0)
	{
		this->Error.Set("pReadReadProc not set.");
		return 0;
	}

	vlUInt uiBytesRead = this->Procs.pReadReadProc(vData, uiBytes, this->pUserData);

	if(uiBytesRead == 0)
	{
		this->Error.Set("pReadReadProc() failed.");
	}

	return uiBytesRead;
}