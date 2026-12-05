/*
 * VTFLib
 * Copyright (C) 2005-2011 Neil Jedrzejewski & Ryan Gregg

 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later
 * version.
 */

#include "VTFLib.h"
#include "VTFWrapper.h"
#include "VTFFile.h"

using namespace VTFLib;

static inline CVTFFile *ToImage(VLImage *pImage)
{
	return reinterpret_cast<CVTFFile *>(pImage);
}

static inline const CVTFFile *ToImage(const VLImage *pImage)
{
	return reinterpret_cast<const CVTFFile *>(pImage);
}

//
// vlCreateImage()
// Create an image handle.
//
VTFLIB_API VLImage *vlCreateImage()
{
	try
	{
		return reinterpret_cast<VLImage *>(new CVTFFile());
	}
	catch(...)
	{
		return 0;
	}
}

//
// vlDeleteImage()
// Delete an image handle and all resources associated with it.
//
VTFLIB_API vlVoid vlDeleteImage(VLImage *pImage)
{
	delete ToImage(pImage);
}

VTFLIB_API const vlChar *vlImageGetLastError(const VLImage *pImage)
{
	if(pImage == 0)
		return "Invalid image handle.";

	return ToImage(pImage)->GetLastError();
}

VTFLIB_API vlVoid vlImageGetDefaultConvertOptions(SVTFConvertOptions *ConvertOptions)
{
	CVTFFile::GetDefaultConvertOptions(*ConvertOptions);
}

VTFLIB_API vlVoid vlImageGetConvertOptions(const VLImage *pImage, SVTFConvertOptions *ConvertOptions)
{
	if(pImage == 0)
	{
		CVTFFile::GetDefaultConvertOptions(*ConvertOptions);
		return;
	}

	*ConvertOptions = ToImage(pImage)->GetConvertOptions();
}

VTFLIB_API vlVoid vlImageSetConvertOptions(VLImage *pImage, const SVTFConvertOptions *ConvertOptions)
{
	if(pImage == 0)
		return;

	ToImage(pImage)->SetConvertOptions(*ConvertOptions);
}

VTFLIB_API vlVoid vlImageSetProc(VLImage *pImage, VLProc Proc, vlVoid *pProc)
{
	if(pImage == 0)
		return;

	ToImage(pImage)->SetProc(Proc, pProc);
}

VTFLIB_API vlVoid *vlImageGetProc(const VLImage *pImage, VLProc Proc)
{
	if(pImage == 0)
		return 0;

	return ToImage(pImage)->GetProc(Proc);
}

VTFLIB_API vlVoid vlImageCreateDefaultCreateStructure(SVTFCreateOptions *VTFCreateOptions)
{
	VTFCreateOptions->uiVersion[0] = VTF_MAJOR_VERSION;
	VTFCreateOptions->uiVersion[1] = VTF_MINOR_VERSION_DEFAULT;

	VTFCreateOptions->ImageFormat = IMAGE_FORMAT_RGBA8888;

	VTFCreateOptions->uiFlags = 0;
	VTFCreateOptions->uiStartFrame = 0;
	VTFCreateOptions->sBumpScale = 1.0f;
	VTFCreateOptions->sReflectivity[0] = 1.0f;
	VTFCreateOptions->sReflectivity[1] = 1.0f;
	VTFCreateOptions->sReflectivity[2] = 1.0f;

	VTFCreateOptions->bMipmaps = vlTrue;
	VTFCreateOptions->MipmapFilter = MIPMAP_FILTER_BOX;

	VTFCreateOptions->bResize = vlFalse;
	VTFCreateOptions->ResizeMethod = RESIZE_NEAREST_POWER2;
	VTFCreateOptions->ResizeFilter = MIPMAP_FILTER_TRIANGLE;
	VTFCreateOptions->uiResizeWidth = 0;
	VTFCreateOptions->uiResizeHeight = 0;

	VTFCreateOptions->bResizeClamp = vlTrue;
	VTFCreateOptions->uiResizeClampWidth = 4096;
	VTFCreateOptions->uiResizeClampHeight = 4096;
	VTFCreateOptions->bResizeClampAspect = vlFalse;

	VTFCreateOptions->bThumbnail = vlTrue;
	VTFCreateOptions->bReflectivity = vlTrue;

	VTFCreateOptions->bGammaCorrection = vlFalse;
	VTFCreateOptions->sGammaCorrection = 2.0f;

	VTFCreateOptions->bSphereMap = vlFalse;
	VTFCreateOptions->bNormalMap = vlFalse;
	VTFCreateOptions->bSRGB = vlFalse;

	VTFCreateOptions->sAuxCompressionLevel = VTF_AUX_COMPRESSION_LEVEL_NONE;
	VTFCreateOptions->sAuxCompressionMethod = AUX_COMPRESSION_METHOD_DEFLATE;
}

VTFLIB_API vlBool vlImageCreate(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, VTFImageFormat ImageFormat, vlBool bThumbnail, vlBool bMipmaps, vlBool bNullImageData)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Create(uiWidth, uiHeight, uiFrames, uiFaces, uiSlices, ImageFormat, bThumbnail, bMipmaps, bNullImageData);
}

VTFLIB_API vlBool vlImageCreateSingle(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlByte *lpImageDataRGBA8888, SVTFCreateOptions *VTFCreateOptions)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Create(uiWidth, uiHeight, lpImageDataRGBA8888, *VTFCreateOptions);
}

VTFLIB_API vlBool vlImageCreateMultiple(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, vlByte **lpImageDataRGBA8888, SVTFCreateOptions *VTFCreateOptions)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Create(uiWidth, uiHeight, uiFrames, uiFaces, uiSlices, lpImageDataRGBA8888, *VTFCreateOptions);
}

VTFLIB_API vlBool vlImageCreateMultipleEx(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, vlByte **lpImageData, SVTFCreateOptions *VTFCreateOptions, VTFImageFormat SourceFormat)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Create(uiWidth, uiHeight, uiFrames, uiFaces, uiSlices, lpImageData, *VTFCreateOptions, SourceFormat);
}

VTFLIB_API vlVoid vlImageDestroy(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->Destroy();
}

VTFLIB_API vlBool vlImageIsLoaded(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->IsLoaded();
}

VTFLIB_API vlBool vlImageLoad(VLImage *pImage, const vlChar *cFileName, vlBool bHeaderOnly)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Load(cFileName, bHeaderOnly);
}

VTFLIB_API vlBool vlImageLoadLump(VLImage *pImage, const vlVoid *lpData, vlUInt uiBufferSize, vlBool bHeaderOnly)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Load(lpData, uiBufferSize, bHeaderOnly);
}

VTFLIB_API vlBool vlImageLoadProc(VLImage *pImage, vlVoid *pUserData, vlBool bHeaderOnly)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Load(pUserData, bHeaderOnly);
}

VTFLIB_API vlBool vlImageSave(VLImage *pImage, const vlChar *cFileName)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Save(cFileName);
}

VTFLIB_API vlBool vlImageSaveLump(VLImage *pImage, vlVoid *lpData, vlUInt uiBufferSize, vlUInt *uiSize)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Save(lpData, uiBufferSize, *uiSize);
}

VTFLIB_API vlBool vlImageSaveProc(VLImage *pImage, vlVoid *pUserData)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
	{
		return vlFalse;
	}

	return Image->Save(pUserData);
}

VTFLIB_API vlUInt vlImageGetMajorVersion(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetMajorVersion();
}

VTFLIB_API vlUInt vlImageGetMinorVersion(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetMinorVersion();
}

VTFLIB_API vlUInt vlImageGetSize(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetSize();
}

VTFLIB_API vlBool vlImageGetSupportsAuxCompression(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GetSupportsAuxCompression();
}

VTFLIB_API vlShort vlImageGetAuxCompressionLevel(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return VTF_AUX_COMPRESSION_LEVEL_NONE;

	return Image->GetAuxCompressionLevel();
}

VTFLIB_API vlBool vlImageSetAuxCompressionLevel(VLImage *pImage, vlShort sLevel)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->SetAuxCompressionLevel(sLevel);
}

VTFLIB_API vlShort vlImageGetAuxCompressionMethod(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return AUX_COMPRESSION_METHOD_DEFLATE;

	return Image->GetAuxCompressionMethod();
}

VTFLIB_API vlBool vlImageSetAuxCompressionMethod(VLImage *pImage, vlShort sMethod)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->SetAuxCompressionMethod(sMethod);
}

VTFLIB_API vlUInt vlImageGetHasImage(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GetHasImage();
}

VTFLIB_API vlUInt vlImageGetWidth(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetWidth();
}

VTFLIB_API vlUInt vlImageGetHeight(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetHeight();
}

VTFLIB_API vlUInt vlImageGetDepth(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetDepth();
}

VTFLIB_API vlUInt vlImageGetFrameCount(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetFrameCount();
}

VTFLIB_API vlUInt vlImageGetFaceCount(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetFaceCount();
}

VTFLIB_API vlUInt vlImageGetMipmapCount(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetMipmapCount();
}

VTFLIB_API vlUInt vlImageGetStartFrame(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetStartFrame();
}

VTFLIB_API vlVoid vlImageSetStartFrame(VLImage *pImage, vlUInt uiStartFrame)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetStartFrame(uiStartFrame);
}

VTFLIB_API vlUInt vlImageGetFlags(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetFlags();
}

VTFLIB_API vlVoid vlImageSetFlags(VLImage *pImage, vlUInt uiFlags)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetFlags(uiFlags);
}

VTFLIB_API vlBool vlImageGetFlag(VLImage *pImage, VTFImageFlag ImageFlag)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GetFlag(ImageFlag);
}

VTFLIB_API vlVoid vlImageSetFlag(VLImage *pImage, VTFImageFlag ImageFlag, vlBool bState)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetFlag(ImageFlag, bState);
}

VTFLIB_API vlSingle vlImageGetBumpmapScale(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0.0f;

	return Image->GetBumpmapScale();
}

VTFLIB_API vlVoid vlImageSetBumpmapScale(VLImage *pImage, vlSingle sBumpmapScale)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetBumpmapScale(sBumpmapScale);
}

VTFLIB_API vlVoid vlImageGetReflectivity(VLImage *pImage, vlSingle *sX, vlSingle *sY, vlSingle *sZ)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->GetReflectivity(*sX, *sY, *sZ);
}

VTFLIB_API vlVoid vlImageSetReflectivity(VLImage *pImage, vlSingle sX, vlSingle sY, vlSingle sZ)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetReflectivity(sX, sY, sZ);
}

VTFLIB_API VTFImageFormat vlImageGetFormat(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return IMAGE_FORMAT_NONE;

	return Image->GetFormat();
}

VTFLIB_API vlByte *vlImageGetData(VLImage *pImage, vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipmapLevel)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetData(uiFrame, uiFace, uiSlice, uiMipmapLevel);
}

VTFLIB_API vlVoid vlImageSetData(VLImage *pImage, vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipmapLevel, vlByte *lpData)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetData(uiFrame, uiFace, uiSlice, uiMipmapLevel, lpData);
}

VTFLIB_API vlBool vlImageGetHasThumbnail(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GetHasThumbnail();
}

VTFLIB_API vlUInt vlImageGetThumbnailWidth(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetThumbnailWidth();
}

VTFLIB_API vlUInt vlImageGetThumbnailHeight(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetThumbnailHeight();
}

VTFLIB_API VTFImageFormat vlImageGetThumbnailFormat(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return IMAGE_FORMAT_NONE;

	return Image->GetThumbnailFormat();
}

VTFLIB_API vlByte *vlImageGetThumbnailData(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetThumbnailData();
}

VTFLIB_API vlVoid vlImageSetThumbnailData(VLImage *pImage, vlByte *lpData)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return;

	Image->SetThumbnailData(lpData);
}

VTFLIB_API vlBool vlImageGetSupportsResources(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GetSupportsResources();
}

VTFLIB_API vlUInt vlImageGetResourceCount(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetResourceCount();
}

VTFLIB_API vlUInt vlImageGetResourceType(VLImage *pImage, vlUInt uiIndex)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetResourceType(uiIndex);
}

VTFLIB_API vlBool vlImageGetHasResource(VLImage *pImage, vlUInt uiType)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GetHasResource(uiType);
}

VTFLIB_API vlVoid *vlImageGetResourceData(VLImage *pImage, vlUInt uiType, vlUInt *uiSize)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->GetResourceData(uiType, *uiSize);
}

VTFLIB_API vlVoid *vlImageSetResourceData(VLImage *pImage, vlUInt uiType, vlUInt uiSize, vlVoid *lpData)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return 0;

	return Image->SetResourceData(uiType, uiSize, lpData);
}

VTFLIB_API vlBool vlImageGenerateMipmaps(VLImage *pImage, vlUInt uiFace, vlUInt uiFrame, VTFMipmapFilter MipmapFilter, vlBool bSRGB)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GenerateMipmaps(uiFace, uiFrame, MipmapFilter, bSRGB);
}

VTFLIB_API vlBool vlImageGenerateAllMipmaps(VLImage *pImage, VTFMipmapFilter MipmapFilter, vlBool bSRGB)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GenerateMipmaps(MipmapFilter, bSRGB);
}

VTFLIB_API vlBool vlImageTruncateMipmaps(VLImage *pImage, vlUInt uiMipmapCount)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->TruncateMipmaps(uiMipmapCount);
}

VTFLIB_API vlBool vlImageGenerateThumbnail(VLImage *pImage, vlBool bSRGB)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GenerateThumbnail(bSRGB);
}

VTFLIB_API vlBool vlImageGenerateNormalMap(VLImage *pImage, vlUInt uiFrame, VTFKernelFilter KernelFilter, VTFHeightConversionMethod HeightConversionMethod, VTFNormalAlphaResult NormalAlphaResult)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GenerateNormalMap(uiFrame, KernelFilter, HeightConversionMethod, NormalAlphaResult);
}

VTFLIB_API vlBool vlImageGenerateAllNormalMaps(VLImage *pImage, VTFKernelFilter KernelFilter, VTFHeightConversionMethod HeightConversionMethod, VTFNormalAlphaResult NormalAlphaResult)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GenerateNormalMap(KernelFilter, HeightConversionMethod, NormalAlphaResult);
}

VTFLIB_API vlBool vlImageGenerateSphereMap(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->GenerateSphereMap();
}

VTFLIB_API vlBool vlImageComputeReflectivity(VLImage *pImage)
{
	CVTFFile *Image = ToImage(pImage);

	if(Image == 0)
		return vlFalse;

	return Image->ComputeReflectivity();
}

VTFLIB_API SVTFImageFormatInfo const *vlImageGetImageFormatInfo(VTFImageFormat ImageFormat)
{
	return &CVTFFile::GetImageFormatInfo(ImageFormat);
}

VTFLIB_API vlBool vlImageGetImageFormatInfoEx(VTFImageFormat ImageFormat, SVTFImageFormatInfo *VTFImageFormatInfo)
{
	if(ImageFormat >= 0 && ImageFormat < IMAGE_FORMAT_COUNT)
	{
		memcpy(VTFImageFormatInfo, &CVTFFile::GetImageFormatInfo(ImageFormat), sizeof(SVTFImageFormatInfo));
		return vlTrue;
	}

	return vlFalse;
}

VTFLIB_API vlUInt vlImageComputeImageSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmaps, VTFImageFormat ImageFormat)
{
	return CVTFFile::ComputeImageSize(uiWidth, uiHeight, uiDepth, uiMipmaps, ImageFormat);
}

VTFLIB_API vlUInt vlImageComputeMipmapCount(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth)
{
	return CVTFFile::ComputeMipmapCount(uiWidth, uiHeight, uiDepth);
}

VTFLIB_API vlVoid vlImageComputeMipmapDimensions(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmapLevel, vlUInt *uiMipmapWidth, vlUInt *uiMipmapHeight, vlUInt *uiMipmapDepth)
{
	CVTFFile::ComputeMipmapDimensions(uiWidth, uiHeight, uiDepth, uiMipmapLevel, *uiMipmapWidth, *uiMipmapHeight, *uiMipmapDepth);
}

VTFLIB_API vlUInt vlImageComputeMipmapSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmapLevel, VTFImageFormat ImageFormat)
{
	return CVTFFile::ComputeMipmapSize(uiWidth, uiHeight, uiDepth, uiMipmapLevel, ImageFormat);
}

VTFLIB_API vlBool vlImageConvertToRGBA8888(VLImage *pImage, vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat)
{
	return CVTFFile::ConvertToRGBA8888(lpSource, lpDest, uiWidth, uiHeight, SourceFormat, pImage ? &ToImage(pImage)->GetConvertOptions() : 0, pImage ? &ToImage(pImage)->GetError() : 0);
}

VTFLIB_API vlBool vlImageConvertFromRGBA8888(VLImage *pImage, vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat DestFormat)
{
	return CVTFFile::ConvertFromRGBA8888(lpSource, lpDest, uiWidth, uiHeight, DestFormat, pImage ? &ToImage(pImage)->GetConvertOptions() : 0, pImage ? &ToImage(pImage)->GetError() : 0);
}

VTFLIB_API vlBool vlImageConvert(VLImage *pImage, vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat, VTFImageFormat DestFormat)
{
	return CVTFFile::Convert(lpSource, lpDest, uiWidth, uiHeight, SourceFormat, DestFormat, pImage ? &ToImage(pImage)->GetConvertOptions() : 0, pImage ? &ToImage(pImage)->GetError() : 0);
}

VTFLIB_API vlBool vlImageIsFloatFormat(VTFImageFormat Format)
{
	return CVTFFile::IsFloatFormat(Format);
}

VTFLIB_API vlBool vlImageResize(VLImage *pImage, vlByte *lpSourceRGBA8888, vlByte *lpDestRGBA8888, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, VTFMipmapFilter ResizeFilter, vlBool bSRGB)
{
	return CVTFFile::Resize(lpSourceRGBA8888, lpDestRGBA8888, uiSourceWidth, uiSourceHeight, uiDestWidth, uiDestHeight, ResizeFilter, bSRGB, pImage ? &ToImage(pImage)->GetError() : 0);
}

VTFLIB_API vlBool vlImageResizeRGBA32F(VLImage *pImage, vlSingle *lpSourceRGBA32F, vlSingle *lpDestRGBA32F, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, VTFMipmapFilter ResizeFilter)
{
	return CVTFFile::ResizeRGBA32F(lpSourceRGBA32F, lpDestRGBA32F, uiSourceWidth, uiSourceHeight, uiDestWidth, uiDestHeight, ResizeFilter, pImage ? &ToImage(pImage)->GetError() : 0);
}

VTFLIB_API vlBool vlImageConvertToDistanceField(VLImage *pImage, vlByte *lpSourceRGBA8888, vlByte *lpDestRGBA8888, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, vlSingle sSpread, vlByte bThreshold, vlBool *pbClipped)
{
	return CVTFFile::ConvertToDistanceField(lpSourceRGBA8888, lpDestRGBA8888, uiSourceWidth, uiSourceHeight, uiDestWidth, uiDestHeight, sSpread, bThreshold, pbClipped, pImage ? &ToImage(pImage)->GetError() : 0);
}

VTFLIB_API vlVoid vlImageDilate(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	CVTFFile::Dilate(lpImageDataRGBA8888, uiWidth, uiHeight);
}

VTFLIB_API vlVoid vlImageDilateRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight)
{
	CVTFFile::DilateRGBA32F(lpImageDataRGBA32F, uiWidth, uiHeight);
}

VTFLIB_API vlVoid vlImageCorrectImageGamma(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight, vlSingle sGammaCorrection)
{
	CVTFFile::CorrectImageGamma(lpImageDataRGBA8888, uiWidth, uiHeight, sGammaCorrection);
}

VTFLIB_API vlVoid vlImageCorrectImageGammaRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight, vlSingle sGammaCorrection)
{
	CVTFFile::CorrectImageGammaRGBA32F(lpImageDataRGBA32F, uiWidth, uiHeight, sGammaCorrection);
}

VTFLIB_API vlVoid vlImageComputeImageReflectivity(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight, vlSingle *sX, vlSingle *sY, vlSingle *sZ)
{
	CVTFFile::ComputeImageReflectivity(lpImageDataRGBA8888, uiWidth, uiHeight, *sX, *sY, *sZ);
}

VTFLIB_API vlVoid vlImageComputeImageReflectivityRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight, vlSingle *sX, vlSingle *sY, vlSingle *sZ)
{
	CVTFFile::ComputeImageReflectivityRGBA32F(lpImageDataRGBA32F, uiWidth, uiHeight, *sX, *sY, *sZ);
}

VTFLIB_API vlVoid vlImageFlipImage(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	CVTFFile::FlipImage(lpImageDataRGBA8888, uiWidth, uiHeight);
}

VTFLIB_API vlVoid vlImageFlipImageRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight)
{
	CVTFFile::FlipImageRGBA32F(lpImageDataRGBA32F, uiWidth, uiHeight);
}

VTFLIB_API vlVoid vlImageMirrorImage(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	CVTFFile::MirrorImage(lpImageDataRGBA8888, uiWidth, uiHeight);
}
