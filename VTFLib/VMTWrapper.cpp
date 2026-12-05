/*
 * VTFLib
 * Copyright (C) 2005-2010 Neil Jedrzejewski & Ryan Gregg

 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later
 * version.
 */

#include <deque>

#include "VTFLib.h"
#include "VMTWrapper.h"
#include "VMTFile.h"

using namespace VTFLib;

struct tagVLMaterial
{
	CVMTFile File;
	std::deque<vlInt> CurrentIndex;
	Nodes::CVMTGroupNode *CurrentNode = 0;
};

//
// vlCreateMaterial()
// Create a material handle.
//
VTFLIB_API VLMaterial *vlCreateMaterial()
{
	try
	{
		return new VLMaterial();
	}
	catch(...)
	{
		return 0;
	}
}

//
// vlDeleteMaterial()
// Delete a material handle and all resources associated with it.
//
VTFLIB_API vlVoid vlDeleteMaterial(VLMaterial *pMaterial)
{
	delete pMaterial;
}

VTFLIB_API const vlChar *vlMaterialGetLastError(const VLMaterial *pMaterial)
{
	if(pMaterial == 0)
		return "Invalid material handle.";

	return pMaterial->File.GetLastError();
}

VTFLIB_API VMTParseMode vlMaterialGetParseMode(const VLMaterial *pMaterial)
{
	if(pMaterial == 0)
		return PARSE_MODE_LOOSE;

	return pMaterial->File.GetParseMode();
}

VTFLIB_API vlBool vlMaterialSetParseMode(VLMaterial *pMaterial, VMTParseMode ParseMode)
{
	if(pMaterial == 0)
		return vlFalse;

	return pMaterial->File.SetParseMode(ParseMode);
}

VTFLIB_API vlVoid vlMaterialSetProc(VLMaterial *pMaterial, VLProc Proc, vlVoid *pProc)
{
	if(pMaterial == 0)
		return;

	pMaterial->File.SetProc(Proc, pProc);
}

VTFLIB_API vlVoid *vlMaterialGetProc(const VLMaterial *pMaterial, VLProc Proc)
{
	if(pMaterial == 0)
		return 0;

	return pMaterial->File.GetProc(Proc);
}

VTFLIB_API vlBool vlMaterialCreate(VLMaterial *pMaterial, const vlChar *cRoot)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	pMaterial->CurrentIndex.clear();
	pMaterial->CurrentNode = 0;

	return Material->Create(cRoot);
}

VTFLIB_API vlVoid vlMaterialDestroy(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return;
	}

	pMaterial->CurrentIndex.clear();
	pMaterial->CurrentNode = 0;

	Material->Destroy();
}

VTFLIB_API vlBool vlMaterialIsLoaded(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	return Material->IsLoaded();
}

VTFLIB_API vlBool vlMaterialLoad(VLMaterial *pMaterial, const vlChar *cFileName)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	pMaterial->CurrentIndex.clear();
	pMaterial->CurrentNode = 0;

	return Material->Load(cFileName);
}

VTFLIB_API vlBool vlMaterialLoadLump(VLMaterial *pMaterial, const vlVoid *lpData, vlUInt uiBufferSize)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	pMaterial->CurrentIndex.clear();
	pMaterial->CurrentNode = 0;

	return Material->Load(lpData, uiBufferSize);
}

VTFLIB_API vlBool vlMaterialLoadProc(VLMaterial *pMaterial, vlVoid *pUserData)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	pMaterial->CurrentIndex.clear();
	pMaterial->CurrentNode = 0;

	return Material->Load(pUserData);
}

VTFLIB_API vlBool vlMaterialSave(VLMaterial *pMaterial, const vlChar *cFileName)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	return Material->Save(cFileName);
}

VTFLIB_API vlBool vlMaterialSaveLump(VLMaterial *pMaterial, vlVoid *lpData, vlUInt uiBufferSize, vlUInt *uiSize)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	return Material->Save(lpData, uiBufferSize, *uiSize);
}

VTFLIB_API vlBool vlMaterialSaveProc(VLMaterial *pMaterial, vlVoid *pUserData)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0)
	{
		return vlFalse;
	}

	return Material->Save(pUserData);
}

//
// vlMaterialGetCurretNode(pMaterial)
// Gets the current node in the transversal.
//
static Nodes::CVMTNode *vlMaterialGetCurretNode(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || pMaterial->CurrentNode == 0)
		return 0;

	vlInt iIndex = pMaterial->CurrentIndex.back();

	if(iIndex == -1 || iIndex == (vlInt)pMaterial->CurrentNode->GetNodeCount())
	{
		return pMaterial->CurrentNode;
	}

	return pMaterial->CurrentNode->GetNode((vlUInt)iIndex);
}

//
// vlMaterialGetCurretNode(pMaterial)
// Gets the current node type in the transversal.
//
static VMTNodeType vlMaterialGetCurretNodeType(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || pMaterial->CurrentNode == 0)
		return NODE_TYPE_COUNT;

	vlInt iIndex = pMaterial->CurrentIndex.back();

	if(iIndex == -1)
	{
		return NODE_TYPE_GROUP;
	}

	if(iIndex == (vlInt)pMaterial->CurrentNode->GetNodeCount())
	{
		return NODE_TYPE_GROUP_END;
	}

	return pMaterial->CurrentNode->GetNode((vlUInt)iIndex)->GetType();
}

//
// vlMaterialGetFirstNode()
// Moves the current node to the stat of the root node.
//
VTFLIB_API vlBool vlMaterialGetFirstNode(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || Material->GetRoot() == 0)
		return vlFalse;

	pMaterial->CurrentNode = Material->GetRoot();
	pMaterial->CurrentIndex.push_back(-1);

	return vlTrue;
}

//
// vlMaterialGetLastNode()
// Moves the current node to the end of the root node.
//
VTFLIB_API vlBool vlMaterialGetLastNode(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || Material->GetRoot() == 0)
		return vlFalse;

	pMaterial->CurrentNode = Material->GetRoot();
	pMaterial->CurrentIndex.push_back(pMaterial->CurrentNode->GetNodeCount());

	return vlTrue;
}

//
// vlMaterialGetNextNode()
// Moves the current node to the next node depth first style.
//
VTFLIB_API vlBool vlMaterialGetNextNode(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || pMaterial->CurrentNode == 0)
		return vlFalse;

	// If we are at the end of the current node, go up a level.
	if(pMaterial->CurrentIndex.back() == (vlInt)pMaterial->CurrentNode->GetNodeCount())
	{
		if(pMaterial->CurrentNode->GetParent() != 0)
		{
			pMaterial->CurrentNode = pMaterial->CurrentNode->GetParent();
			pMaterial->CurrentIndex.pop_back();

			return vlTrue;
		}
		else
		{
			return vlFalse;
		}
	}

	// Go to the next node in the current node.
	pMaterial->CurrentIndex.back()++;

	// Check if we are at the end.
	if(pMaterial->CurrentIndex.back() == (vlInt)pMaterial->CurrentNode->GetNodeCount())
	{
		return vlTrue;
	}

	Nodes::CVMTNode *VMTNode = pMaterial->CurrentNode->GetNode((vlUInt)pMaterial->CurrentIndex.back());

	// If the current node is a group, enter it at the start.
	if(VMTNode->GetType() == NODE_TYPE_GROUP)
	{
		pMaterial->CurrentNode = static_cast<Nodes::CVMTGroupNode *>(VMTNode);
		pMaterial->CurrentIndex.push_back(-1);
	}

	return vlTrue;
}

//
// vlMaterialGetPreviousNode()
// Moves the current node to the previous node depth first style.  This
// is the reverse of vlMaterialGetNextNode().
//
VTFLIB_API vlBool vlMaterialGetPreviousNode(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || pMaterial->CurrentNode == 0)
		return vlFalse;

	// If we are at the start of the current node, go up a level.
	if(pMaterial->CurrentIndex.back() == -1)
	{
		if(pMaterial->CurrentNode->GetParent() != 0)
		{
			pMaterial->CurrentNode = pMaterial->CurrentNode->GetParent();
			pMaterial->CurrentIndex.pop_back();

			return vlTrue;
		}
		else
		{
			return vlFalse;
		}
	}

	// Go to the previous node in the current node.
	pMaterial->CurrentIndex.back()--;

	// Check if we are at the start.
	if(pMaterial->CurrentIndex.back() == -1)
	{
		return vlTrue;
	}

	Nodes::CVMTNode *VMTNode = pMaterial->CurrentNode->GetNode((vlUInt)pMaterial->CurrentIndex.back());

	// If the current node is a group, enter it at the end.
	if(VMTNode->GetType() == NODE_TYPE_GROUP)
	{
		pMaterial->CurrentNode = static_cast<Nodes::CVMTGroupNode *>(VMTNode);
		pMaterial->CurrentIndex.push_back(pMaterial->CurrentNode->GetNodeCount());
	}

	return vlTrue;
}

//
// vlMaterialGetParentNode()
// Moves the current node to the current node's parent.
//
VTFLIB_API vlBool vlMaterialGetParentNode(VLMaterial *pMaterial)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || pMaterial->CurrentNode == 0)
		return vlFalse;

	// If we are not the root node, go up a level.
	if(pMaterial->CurrentNode->GetParent() != 0)
	{
		pMaterial->CurrentNode = pMaterial->CurrentNode->GetParent();
		pMaterial->CurrentIndex.pop_back();

		return vlTrue;
	}

	return vlFalse;
}

//
// vlMaterialGetParentNode()
// Moves the current node to the specified child node of the current node.
//
VTFLIB_API vlBool vlMaterialGetChildNode(VLMaterial *pMaterial, const vlChar *cName)
{
	CVMTFile *Material = pMaterial != 0 ? &pMaterial->File : 0;

	if(Material == 0 || pMaterial->CurrentNode == 0)
		return vlFalse;

	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	// Only groups have children.
	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_GROUP)
		return vlFalse;

	Nodes::CVMTGroupNode *VMTGroupNode = static_cast<Nodes::CVMTGroupNode *>(VMTNode);

	// Search for the specified child.
	for(vlUInt i = 0; i < VMTGroupNode->GetNodeCount(); i++)
	{
		VMTNode = VMTGroupNode->GetNode(i);
		if(_stricmp(VMTNode->GetName(), cName) == 0)
		{
			// If the child is a group, enter it at the start.
			if(VMTNode->GetType() == NODE_TYPE_GROUP)
			{
				pMaterial->CurrentNode = static_cast<Nodes::CVMTGroupNode *>(VMTNode);
				pMaterial->CurrentIndex.push_back(-1);
			}
			else
			{
				pMaterial->CurrentIndex.back() = (vlInt)i;
			}

			return vlTrue;
		}
	}

	return vlFalse;
}

//
// vlMaterialGetNodeName()
// Gets the current node's name.
//
VTFLIB_API const vlChar *vlMaterialGetNodeName(VLMaterial *pMaterial)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0)
		return 0;

	return VMTNode->GetName();
}

//
// vlMaterialSetNodeName()
// Sets the current node's name.
//
VTFLIB_API vlVoid vlMaterialSetNodeName(VLMaterial *pMaterial, const vlChar *cName)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0)
		return;

	VMTNode->SetName(cName);
}

//
// GetNodeType()
// Get the type of node.  Returns VL_NODE_UNKOWN at the end of a group.
// For example, subsequent calls to vlGetNextNode() may return the following
// structure.  After the last VL_NODE_UNKOWN, vlGetNextNode() will fail.
//
// NODE_TYPE_GROUP
//   NODE_TYPE_GROUP
//     NODE_TYPE_STRING
//     NODE_TYPE_INTEGER
//   NODE_TYPE_GROUP_END
//   NODE_TYPE_GROUP
//     NODE_TYPE_SINGLE
//     NODE_TYPE_SINGLE
//   NODE_TYPE_GROUP_END
//   NODE_TYPE_STRING
// NODE_TYPE_GROUP_END
//
VTFLIB_API VMTNodeType vlMaterialGetNodeType(VLMaterial *pMaterial)
{
	return vlMaterialGetCurretNodeType(pMaterial);
}

//
// vlMaterialGetNodeString()
// If the current node is a string node, this gets its value.
//
VTFLIB_API const vlChar *vlMaterialGetNodeString(VLMaterial *pMaterial)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_STRING)
		return 0;

	return static_cast<Nodes::CVMTStringNode *>(VMTNode)->GetValue();
}

//
// vlMaterialSetNodeString()
// If the current node is a string node, this sets its value.
//
VTFLIB_API vlVoid vlMaterialSetNodeString(VLMaterial *pMaterial, const vlChar *cValue)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_STRING)
		return;

	static_cast<Nodes::CVMTStringNode *>(VMTNode)->SetValue(cValue);
}

//
// vlMaterialGetNodeInteger()
// If the current node is a integer node, this gets its value.
//
VTFLIB_API vlUInt vlMaterialGetNodeInteger(VLMaterial *pMaterial)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_INTEGER)
		return 0;

	return static_cast<Nodes::CVMTIntegerNode *>(VMTNode)->GetValue();
}

//
// vlMaterialSetNodeInteger()
// If the current node is a integer node, this sets its value.
//
VTFLIB_API vlVoid vlMaterialSetNodeInteger(VLMaterial *pMaterial, vlUInt iValue)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_INTEGER)
		return;

	static_cast<Nodes::CVMTIntegerNode *>(VMTNode)->SetValue(iValue);
}

//
// vlMaterialGetNodeSingle()
// If the current node is a single node, this gets its value.
//
VTFLIB_API vlFloat vlMaterialGetNodeSingle(VLMaterial *pMaterial)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_SINGLE)
		return 0.0f;

	return static_cast<Nodes::CVMTSingleNode *>(VMTNode)->GetValue();
}

//
// vlMaterialSetNodeSingle()
// If the current node is a single node, this sets its value.
//
VTFLIB_API vlVoid vlMaterialSetNodeSingle(VLMaterial *pMaterial, vlFloat sValue)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_SINGLE)
		return;

	static_cast<Nodes::CVMTSingleNode *>(VMTNode)->SetValue(sValue);
}

//
// vlMaterialAddNodeGroup()
// If the current node is a group node, this adds a group node to the current node.
//
VTFLIB_API vlVoid vlMaterialAddNodeGroup(VLMaterial *pMaterial, const vlChar *cName)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_GROUP)
		return;

	static_cast<Nodes::CVMTGroupNode *>(VMTNode)->AddGroupNode(cName);
}

//
// vlMaterialAddNodeString()
// If the current node is a group node, this adds a string node to the current node.
//
VTFLIB_API vlVoid vlMaterialAddNodeString(VLMaterial *pMaterial, const vlChar *cName, const vlChar *cValue)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_GROUP)
		return;

	static_cast<Nodes::CVMTGroupNode *>(VMTNode)->AddStringNode(cName, cValue);
}

//
// vlMaterialAddNodeInteger()
// If the current node is a group node, this adds a integer node to the current node.
//
VTFLIB_API vlVoid vlMaterialAddNodeInteger(VLMaterial *pMaterial, const vlChar *cName, vlUInt iValue)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_GROUP)
		return;

	static_cast<Nodes::CVMTGroupNode *>(VMTNode)->AddIntegerNode(cName, iValue);
}

//
// vlMaterialAddNodeSingle()
// If the current node is a group node, this adds a single node to the current node.
//
VTFLIB_API vlVoid vlMaterialAddNodeSingle(VLMaterial *pMaterial, const vlChar *cName, vlFloat sValue)
{
	Nodes::CVMTNode *VMTNode = vlMaterialGetCurretNode(pMaterial);

	if(VMTNode == 0 || VMTNode->GetType() != NODE_TYPE_GROUP)
		return;

	static_cast<Nodes::CVMTGroupNode *>(VMTNode)->AddSingleNode(cName, sValue);
}
