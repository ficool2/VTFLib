/*
 * VTFLib
 * Copyright (C) 2005-2010 Neil Jedrzejewski & Ryan Gregg

 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later
 * version.
 */

#include "Proc.h"

using namespace VTFLib;

vlVoid SVLProcs::Set(VLProc Proc, vlVoid *pProc)
{
	switch(Proc)
	{
	case PROC_READ_CLOSE:
		this->pReadCloseProc = (PReadCloseProc)pProc;
		break;
	case PROC_READ_OPEN:
		this->pReadOpenProc = (PReadOpenProc)pProc;
		break;
	case PROC_READ_READ:
		this->pReadReadProc = (PReadReadProc)pProc;
		break;
	case PROC_READ_SEEK:
		this->pReadSeekProc = (PReadSeekProc)pProc;
		break;
	case PROC_READ_SIZE:
		this->pReadSizeProc = (PReadSizeProc)pProc;
		break;
	case PROC_READ_TELL:
		this->pReadTellProc = (PReadTellProc)pProc;
		break;
	case PROC_WRITE_CLOSE:
		this->pWriteCloseProc = (PWriteCloseProc)pProc;
		break;
	case PROC_WRITE_OPEN:
		this->pWriteOpenProc = (PWriteOpenProc)pProc;
		break;
	case PROC_WRITE_WRITE:
		this->pWriteWriteProc = (PWriteWriteProc)pProc;
		break;
	case PROC_WRITE_SEEK:
		this->pWriteSeekProc = (PWriteSeekProc)pProc;
		break;
	case PROC_WRITE_SIZE:
		this->pWriteSizeProc = (PWriteSizeProc)pProc;
		break;
	case PROC_WRITE_TELL:
		this->pWriteTellProc = (PWriteTellProc)pProc;
		break;
	}
}

vlVoid *SVLProcs::Get(VLProc Proc) const
{
	switch(Proc)
	{
	case PROC_READ_CLOSE:
		return (vlVoid *)this->pReadCloseProc;
	case PROC_READ_OPEN:
		return (vlVoid *)this->pReadOpenProc;
	case PROC_READ_READ:
		return (vlVoid *)this->pReadReadProc;
	case PROC_READ_SEEK:
		return (vlVoid *)this->pReadSeekProc;
	case PROC_READ_SIZE:
		return (vlVoid *)this->pReadSizeProc;
	case PROC_READ_TELL:
		return (vlVoid *)this->pReadTellProc;
	case PROC_WRITE_CLOSE:
		return (vlVoid *)this->pWriteCloseProc;
	case PROC_WRITE_OPEN:
		return (vlVoid *)this->pWriteOpenProc;
	case PROC_WRITE_WRITE:
		return (vlVoid *)this->pWriteWriteProc;
	case PROC_WRITE_SEEK:
		return (vlVoid *)this->pWriteSeekProc;
	case PROC_WRITE_SIZE:
		return (vlVoid *)this->pWriteSizeProc;
	case PROC_WRITE_TELL:
		return (vlVoid *)this->pWriteTellProc;
	default:
		return 0;
	}
}