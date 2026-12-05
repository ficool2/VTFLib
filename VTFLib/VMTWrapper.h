/*
 * VTFLib
 * Copyright (C) 2005-2010 Neil Jedrzejewski & Ryan Gregg

 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later
 * version.
 */

#ifndef VTFWRAPPER_H
#define VTFWRAPPER_H

#include "stdafx.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tagVLMaterial VLMaterial;

//
// Memory managment routines.
//

VTFLIB_API VLMaterial *vlCreateMaterial();
VTFLIB_API vlVoid vlDeleteMaterial(VLMaterial *pMaterial);

VTFLIB_API const vlChar *vlMaterialGetLastError(const VLMaterial *pMaterial);

VTFLIB_API VMTParseMode vlMaterialGetParseMode(const VLMaterial *pMaterial);
VTFLIB_API vlBool vlMaterialSetParseMode(VLMaterial *pMaterial, VMTParseMode ParseMode);

VTFLIB_API vlVoid vlMaterialSetProc(VLMaterial *pMaterial, VLProc Proc, vlVoid *pProc);
VTFLIB_API vlVoid *vlMaterialGetProc(const VLMaterial *pMaterial, VLProc Proc);

//
// Library routines.  (Basically class wrappers.)
//

VTFLIB_API vlBool vlMaterialCreate(VLMaterial *pMaterial, const vlChar *cRoot);
VTFLIB_API vlVoid vlMaterialDestroy(VLMaterial *pMaterial);

VTFLIB_API vlBool vlMaterialIsLoaded(VLMaterial *pMaterial);

VTFLIB_API vlBool vlMaterialLoad(VLMaterial *pMaterial, const vlChar *cFileName);
VTFLIB_API vlBool vlMaterialLoadLump(VLMaterial *pMaterial, const vlVoid *lpData, vlUInt uiBufferSize);
VTFLIB_API vlBool vlMaterialLoadProc(VLMaterial *pMaterial, vlVoid *pUserData);

VTFLIB_API vlBool vlMaterialSave(VLMaterial *pMaterial, const vlChar *cFileName);
VTFLIB_API vlBool vlMaterialSaveLump(VLMaterial *pMaterial, vlVoid *lpData, vlUInt uiBufferSize, vlUInt *uiSize);
VTFLIB_API vlBool vlMaterialSaveProc(VLMaterial *pMaterial, vlVoid *pUserData);

//
// Node routines.
//

VTFLIB_API vlBool vlMaterialGetFirstNode(VLMaterial *pMaterial);
VTFLIB_API vlBool vlMaterialGetLastNode(VLMaterial *pMaterial);
VTFLIB_API vlBool vlMaterialGetNextNode(VLMaterial *pMaterial);
VTFLIB_API vlBool vlMaterialGetPreviousNode(VLMaterial *pMaterial);

VTFLIB_API vlBool vlMaterialGetParentNode(VLMaterial *pMaterial);
VTFLIB_API vlBool vlMaterialGetChildNode(VLMaterial *pMaterial, const vlChar *cName);

VTFLIB_API const vlChar *vlMaterialGetNodeName(VLMaterial *pMaterial);
VTFLIB_API vlVoid vlMaterialSetNodeName(VLMaterial *pMaterial, const vlChar *cName);

VTFLIB_API VMTNodeType vlMaterialGetNodeType(VLMaterial *pMaterial);

VTFLIB_API const vlChar *vlMaterialGetNodeString(VLMaterial *pMaterial);
VTFLIB_API vlVoid vlMaterialSetNodeString(VLMaterial *pMaterial, const vlChar *cValue);

VTFLIB_API vlUInt vlMaterialGetNodeInteger(VLMaterial *pMaterial);
VTFLIB_API vlVoid vlMaterialSetNodeInteger(VLMaterial *pMaterial, vlUInt iValue);

VTFLIB_API vlFloat vlMaterialGetNodeSingle(VLMaterial *pMaterial);
VTFLIB_API vlVoid vlMaterialSetNodeSingle(VLMaterial *pMaterial, vlFloat sValue);

VTFLIB_API vlVoid vlMaterialAddNodeGroup(VLMaterial *pMaterial, const vlChar *cName);
VTFLIB_API vlVoid vlMaterialAddNodeString(VLMaterial *pMaterial, const vlChar *cName, const vlChar *cValue);
VTFLIB_API vlVoid vlMaterialAddNodeInteger(VLMaterial *pMaterial, const vlChar *cName, vlUInt iValue);
VTFLIB_API vlVoid vlMaterialAddNodeSingle(VLMaterial *pMaterial, const vlChar *cName, vlFloat sValue);

#ifdef __cplusplus
}
#endif

#endif