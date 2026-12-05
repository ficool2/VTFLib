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

typedef struct tagVLImage VLImage;

//
// Memory managment routines.
//

VTFLIB_API VLImage *vlCreateImage();
VTFLIB_API vlVoid vlDeleteImage(VLImage *pImage);

VTFLIB_API const vlChar *vlImageGetLastError(const VLImage *pImage);

VTFLIB_API vlVoid vlImageGetDefaultConvertOptions(SVTFConvertOptions *ConvertOptions);
VTFLIB_API vlVoid vlImageGetConvertOptions(const VLImage *pImage, SVTFConvertOptions *ConvertOptions);
VTFLIB_API vlVoid vlImageSetConvertOptions(VLImage *pImage, const SVTFConvertOptions *ConvertOptions);

VTFLIB_API vlVoid vlImageSetProc(VLImage *pImage, VLProc Proc, vlVoid *pProc);
VTFLIB_API vlVoid *vlImageGetProc(const VLImage *pImage, VLProc Proc);

//
// Library routines.  (Basically class wrappers.)
//

VTFLIB_API vlVoid vlImageCreateDefaultCreateStructure(SVTFCreateOptions *VTFCreateOptions);

VTFLIB_API vlBool vlImageCreate(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, VTFImageFormat ImageFormat, vlBool bThumbnail, vlBool bMipmaps, vlBool bNullImageData);
VTFLIB_API vlBool vlImageCreateSingle(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlByte *lpImageDataRGBA8888, SVTFCreateOptions *VTFCreateOptions);
VTFLIB_API vlBool vlImageCreateMultiple(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, vlByte **lpImageDataRGBA8888, SVTFCreateOptions *VTFCreateOptions);
VTFLIB_API vlBool vlImageCreateMultipleEx(VLImage *pImage, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, vlByte **lpImageData, SVTFCreateOptions *VTFCreateOptions, VTFImageFormat SourceFormat);
VTFLIB_API vlVoid vlImageDestroy(VLImage *pImage);

VTFLIB_API vlBool vlImageIsLoaded(VLImage *pImage);

VTFLIB_API vlBool vlImageLoad(VLImage *pImage, const vlChar *cFileName, vlBool bHeaderOnly);
VTFLIB_API vlBool vlImageLoadLump(VLImage *pImage, const vlVoid *lpData, vlUInt uiBufferSize, vlBool bHeaderOnly);
VTFLIB_API vlBool vlImageLoadProc(VLImage *pImage, vlVoid *pUserData, vlBool bHeaderOnly);

VTFLIB_API vlBool vlImageSave(VLImage *pImage, const vlChar *cFileName);
VTFLIB_API vlBool vlImageSaveLump(VLImage *pImage, vlVoid *lpData, vlUInt uiBufferSize, vlUInt *uiSize);
VTFLIB_API vlBool vlImageSaveProc(VLImage *pImage, vlVoid *pUserData);

//
// Image routines.
//

VTFLIB_API vlUInt vlImageGetHasImage(VLImage *pImage);

VTFLIB_API vlUInt vlImageGetMajorVersion(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetMinorVersion(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetSize(VLImage *pImage);

VTFLIB_API vlBool vlImageGetSupportsAuxCompression(VLImage *pImage);
VTFLIB_API vlShort vlImageGetAuxCompressionLevel(VLImage *pImage);
VTFLIB_API vlBool vlImageSetAuxCompressionLevel(VLImage *pImage, vlShort sLevel);
VTFLIB_API vlShort vlImageGetAuxCompressionMethod(VLImage *pImage);
VTFLIB_API vlBool vlImageSetAuxCompressionMethod(VLImage *pImage, vlShort sMethod);

VTFLIB_API vlUInt vlImageGetWidth(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetHeight(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetDepth(VLImage *pImage);

VTFLIB_API vlUInt vlImageGetFrameCount(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetFaceCount(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetMipmapCount(VLImage *pImage);

VTFLIB_API vlUInt vlImageGetStartFrame(VLImage *pImage);
VTFLIB_API vlVoid vlImageSetStartFrame(VLImage *pImage, vlUInt uiStartFrame);

VTFLIB_API vlUInt vlImageGetFlags(VLImage *pImage);
VTFLIB_API vlVoid vlImageSetFlags(VLImage *pImage, vlUInt uiFlags);

VTFLIB_API vlBool vlImageGetFlag(VLImage *pImage, VTFImageFlag ImageFlag);
VTFLIB_API vlVoid vlImageSetFlag(VLImage *pImage, VTFImageFlag ImageFlag, vlBool bState);

VTFLIB_API vlSingle vlImageGetBumpmapScale(VLImage *pImage);
VTFLIB_API vlVoid vlImageSetBumpmapScale(VLImage *pImage, vlSingle sBumpmapScale);

VTFLIB_API vlVoid vlImageGetReflectivity(VLImage *pImage, vlSingle *sX, vlSingle *sY, vlSingle *sZ);
VTFLIB_API vlVoid vlImageSetReflectivity(VLImage *pImage, vlSingle sX, vlSingle sY, vlSingle sZ);

VTFLIB_API VTFImageFormat vlImageGetFormat(VLImage *pImage);

VTFLIB_API vlByte *vlImageGetData(VLImage *pImage, vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipmapLevel);
VTFLIB_API vlVoid vlImageSetData(VLImage *pImage, vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipmapLevel, vlByte *lpData);

//
// Thumbnail routines.
//

VTFLIB_API vlBool vlImageGetHasThumbnail(VLImage *pImage);

VTFLIB_API vlUInt vlImageGetThumbnailWidth(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetThumbnailHeight(VLImage *pImage);

VTFLIB_API VTFImageFormat vlImageGetThumbnailFormat(VLImage *pImage);

VTFLIB_API vlByte *vlImageGetThumbnailData(VLImage *pImage);
VTFLIB_API vlVoid vlImageSetThumbnailData(VLImage *pImage, vlByte *lpData);

//
// Resource routines.
//

VTFLIB_API vlBool vlImageGetSupportsResources(VLImage *pImage);

VTFLIB_API vlUInt vlImageGetResourceCount(VLImage *pImage);
VTFLIB_API vlUInt vlImageGetResourceType(VLImage *pImage, vlUInt uiIndex);
VTFLIB_API vlBool vlImageGetHasResource(VLImage *pImage, vlUInt uiType);

VTFLIB_API vlVoid *vlImageGetResourceData(VLImage *pImage, vlUInt uiType, vlUInt *uiSize);
VTFLIB_API vlVoid *vlImageSetResourceData(VLImage *pImage, vlUInt uiType, vlUInt uiSize, vlVoid *lpData);

//
// Helper routines.
//

VTFLIB_API vlBool vlImageGenerateMipmaps(VLImage *pImage, vlUInt uiFace, vlUInt uiFrame, VTFMipmapFilter MipmapFilter, vlBool bSRGB);
VTFLIB_API vlBool vlImageGenerateAllMipmaps(VLImage *pImage, VTFMipmapFilter MipmapFilter, vlBool bSRGB);

VTFLIB_API vlBool vlImageTruncateMipmaps(VLImage *pImage, vlUInt uiMipmapCount);

VTFLIB_API vlBool vlImageGenerateThumbnail(VLImage *pImage, vlBool bSRGB);

VTFLIB_API vlBool vlImageGenerateNormalMap(VLImage *pImage, vlUInt uiFrame, VTFKernelFilter KernelFilter, VTFHeightConversionMethod HeightConversionMethod, VTFNormalAlphaResult NormalAlphaResult);
VTFLIB_API vlBool vlImageGenerateAllNormalMaps(VLImage *pImage, VTFKernelFilter KernelFilter, VTFHeightConversionMethod HeightConversionMethod, VTFNormalAlphaResult NormalAlphaResult);

VTFLIB_API vlBool vlImageGenerateSphereMap(VLImage *pImage);

VTFLIB_API vlBool vlImageComputeReflectivity(VLImage *pImage);

//
// Conversion routines.
//

VTFLIB_API SVTFImageFormatInfo const *vlImageGetImageFormatInfo(VTFImageFormat ImageFormat);
VTFLIB_API vlBool vlImageGetImageFormatInfoEx(VTFImageFormat ImageFormat, SVTFImageFormatInfo *VTFImageFormatInfo);

VTFLIB_API vlUInt vlImageComputeImageSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmaps, VTFImageFormat ImageFormat);

VTFLIB_API vlUInt vlImageComputeMipmapCount(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth);
VTFLIB_API vlVoid vlImageComputeMipmapDimensions(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmapLevel, vlUInt *uiMipmapWidth, vlUInt *uiMipmapHeight, vlUInt *uiMipmapDepth);
VTFLIB_API vlUInt vlImageComputeMipmapSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmapLevel, VTFImageFormat ImageFormat);


VTFLIB_API vlBool vlImageConvertToRGBA8888(VLImage *pImage, vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat);
VTFLIB_API vlBool vlImageConvertFromRGBA8888(VLImage *pImage, vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat DestFormat);

VTFLIB_API vlBool vlImageConvert(VLImage *pImage, vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat, VTFImageFormat DestFormat);
VTFLIB_API vlBool vlImageIsFloatFormat(VTFImageFormat Format);

VTFLIB_API vlBool vlImageResize(VLImage *pImage, vlByte *lpSourceRGBA8888, vlByte *lpDestRGBA8888, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, VTFMipmapFilter ResizeFilter, vlBool bSRGB);
VTFLIB_API vlBool vlImageResizeRGBA32F(VLImage *pImage, vlSingle *lpSourceRGBA32F, vlSingle *lpDestRGBA32F, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, VTFMipmapFilter ResizeFilter);

VTFLIB_API vlBool vlImageConvertToDistanceField(VLImage *pImage, vlByte *lpSourceRGBA8888, vlByte *lpDestRGBA8888, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, vlSingle sSpread, vlByte bThreshold, vlBool *pbClipped);

VTFLIB_API vlVoid vlImageDilate(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight);
VTFLIB_API vlVoid vlImageDilateRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight);

VTFLIB_API vlVoid vlImageCorrectImageGamma(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight, vlSingle sGammaCorrection);
VTFLIB_API vlVoid vlImageCorrectImageGammaRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight, vlSingle sGammaCorrection);
VTFLIB_API vlVoid vlImageComputeImageReflectivity(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight, vlSingle *sX, vlSingle *sY, vlSingle *sZ);
VTFLIB_API vlVoid vlImageComputeImageReflectivityRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight, vlSingle *sX, vlSingle *sY, vlSingle *sZ);

VTFLIB_API vlVoid vlImageFlipImage(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight);
VTFLIB_API vlVoid vlImageFlipImageRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight);
VTFLIB_API vlVoid vlImageMirrorImage(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight);

#ifdef __cplusplus
}
#endif

#endif