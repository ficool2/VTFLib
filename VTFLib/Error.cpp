/*
 * VTFLib
 * Copyright (C) 2005-2010 Neil Jedrzejewski & Ryan Gregg

 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later
 * version.
 */

#include "Error.h"

#include <errno.h>

using namespace VTFLib::Diagnostics;

vlVoid CError::Clear()
{
	this->sErrorMessage.clear();
}

const vlChar *CError::Get() const
{
	return this->sErrorMessage.c_str();
}

vlVoid CError::SetFormatted(const vlChar *cFormat, ...)
{
	vlChar cBuffer[2048];

	va_list ArgumentList;
	va_start(ArgumentList, cFormat);
	vsnprintf(cBuffer, sizeof(cBuffer), cFormat, ArgumentList);
	va_end(ArgumentList);

	this->Set(cBuffer, vlFalse);
}

vlVoid CError::Set(const vlChar *cErrorMessage, vlBool bSystemError)
{
	vlChar cBuffer[2048];
	if(bSystemError)
	{
#ifdef _WIN32
		LPSTR lpMessage = NULL;
		vlUInt uiLastError = GetLastError(); 

		if(FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM, NULL, uiLastError, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&lpMessage, 0, NULL))
		{
			snprintf(cBuffer, sizeof(cBuffer), "%s\n\nSystem Error: 0x%.8x:\n%s", cErrorMessage, uiLastError, lpMessage); 

			LocalFree(lpMessage);
		}
		else
		{
			snprintf(cBuffer, sizeof(cBuffer), "%s\n\nSystem Error: 0x%.8x.", cErrorMessage, uiLastError); 
		}
#else
		vlUInt uiLastError = (vlUInt)errno;

		snprintf(cBuffer, sizeof(cBuffer), "%s\n\nSystem Error: 0x%.8x:\n%s", cErrorMessage, uiLastError, strerror(errno));
#endif
	}
	else
	{
		snprintf(cBuffer, sizeof(cBuffer), "%s", cErrorMessage); 
	}
	
	this->sErrorMessage = cBuffer;
}