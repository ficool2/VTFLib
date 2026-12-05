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
#include "VTFFile.h"
#include "VTFFormat.h"
#include "VTFDXTn.h"
#include "VTFMathlib.h"

#include "compressonator.h"

#include "miniz.h"
#include "zstd.h"

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize.h"

#define _USE_MATH_DEFINES
#include <math.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <type_traits>
#include <vector>

using namespace VTFLib;

// Class construction
// ------------------
CVTFFile::CVTFFile()
{
	this->Header = 0;

	this->uiImageBufferSize = 0;
	this->lpImageData = 0;

	this->uiThumbnailBufferSize = 0;
	this->lpThumbnailImageData = 0;

	this->sAuxCompressionLevel = VTF_AUX_COMPRESSION_LEVEL_NONE;
	this->sAuxCompressionMethod = AUX_COMPRESSION_METHOD_DEFLATE;

	this->uiAuxCompressedBufferSize = 0;
	this->lpAuxCompressedData = 0;
	this->lpAuxCompressionInfo = 0;
	this->uiAuxCompressionInfoSize = 0;

	CVTFFile::GetDefaultConvertOptions(this->ConvertOptions);
}

//
// CVTFFile()
// Copy constructor.
//
CVTFFile::CVTFFile(const CVTFFile &VTFFile)
{
	this->Header = 0;

	this->uiImageBufferSize = 0;
	this->lpImageData = 0;

	this->uiThumbnailBufferSize = 0;
	this->lpThumbnailImageData = 0;

	this->sAuxCompressionLevel = VTF_AUX_COMPRESSION_LEVEL_NONE;
	this->sAuxCompressionMethod = AUX_COMPRESSION_METHOD_DEFLATE;

	this->uiAuxCompressedBufferSize = 0;
	this->lpAuxCompressedData = 0;
	this->lpAuxCompressionInfo = 0;
	this->uiAuxCompressionInfoSize = 0;

	this->ConvertOptions = VTFFile.ConvertOptions;
	this->Procs = VTFFile.Procs;

	if(VTFFile.IsLoaded())
	{
		this->Header = new SVTFHeader;
		memcpy(this->Header, VTFFile.Header, sizeof(SVTFHeader));

		this->sAuxCompressionLevel = VTFFile.sAuxCompressionLevel;
		this->sAuxCompressionMethod = VTFFile.sAuxCompressionMethod;

		if(VTFFile.GetHasImage())
		{
			this->uiImageBufferSize = VTFFile.uiImageBufferSize;
			this->lpImageData = new vlByte[this->uiImageBufferSize];
			memcpy(this->lpImageData, VTFFile.lpImageData, this->uiImageBufferSize);
		}

		if(VTFFile.GetHasThumbnail())
		{
			this->uiThumbnailBufferSize = VTFFile.uiThumbnailBufferSize;
			this->lpThumbnailImageData = new vlByte[this->uiThumbnailBufferSize];
			memcpy(this->lpThumbnailImageData, VTFFile.lpThumbnailImageData, this->uiThumbnailBufferSize);
		}
	}
}

//
// CVTFFile()
// Copy constructor.  Converts VTFFile to ImageFormat.
//
CVTFFile::CVTFFile(const CVTFFile &VTFFile, VTFImageFormat ImageFormat)
{
	this->Header = 0;

	this->uiImageBufferSize = 0;
	this->lpImageData = 0;

	this->uiThumbnailBufferSize = 0;
	this->lpThumbnailImageData = 0;

	this->sAuxCompressionLevel = VTF_AUX_COMPRESSION_LEVEL_NONE;
	this->sAuxCompressionMethod = AUX_COMPRESSION_METHOD_DEFLATE;

	this->uiAuxCompressedBufferSize = 0;
	this->lpAuxCompressedData = 0;
	this->lpAuxCompressionInfo = 0;
	this->uiAuxCompressionInfoSize = 0;

	this->ConvertOptions = VTFFile.ConvertOptions;
	this->Procs = VTFFile.Procs;

	if(VTFFile.IsLoaded())
	{
		this->Header = new SVTFHeader;
		memcpy(this->Header, VTFFile.Header, sizeof(SVTFHeader));

		this->sAuxCompressionLevel = VTFFile.sAuxCompressionLevel;
		this->sAuxCompressionMethod = VTFFile.sAuxCompressionMethod;

		// Set new format.
		this->Header->ImageFormat = ImageFormat;

		// Check flags.
		//if(this->Header->Version[0] < VTF_MAJOR_VERSION || (this->Header->Version[0] == VTF_MAJOR_VERSION && this->Header->Version[1] <= VTF_MINOR_VERSION_MIN_RESOURCE))
		//{
		//	if(!this->GetImageFormatInfo(ImageFormat).bIsCompressed)
		//	{
		//		this->Header->Flags |= TEXTUREFLAGS_DEPRECATED_NOCOMPRESS;
		//	}
		//	else
		//	{
		//		this->Header->Flags &= ~TEXTUREFLAGS_DEPRECATED_NOCOMPRESS;
		//	}
		//}

		if(this->GetImageFormatInfo(ImageFormat).uiAlphaBitsPerPixel == 1)
		{
			this->Header->Flags |= TEXTUREFLAGS_ONEBITALPHA;
		}
		else
		{
			this->Header->Flags &= ~TEXTUREFLAGS_ONEBITALPHA;
		}

		if(this->GetImageFormatInfo(ImageFormat).uiAlphaBitsPerPixel > 1)
		{
			this->Header->Flags |= TEXTUREFLAGS_EIGHTBITALPHA;
		}
		else
		{
			this->Header->Flags &= ~TEXTUREFLAGS_EIGHTBITALPHA;
		}

		// Convert image data.
		if(VTFFile.GetHasImage())
		{
			vlUInt uiFrames = VTFFile.GetFrameCount();
			vlUInt uiFaces = VTFFile.GetFaceCount();
			vlUInt uiMipmaps = VTFFile.GetMipmapCount();
			vlUInt uiSlices = VTFFile.GetDepth();

			this->uiImageBufferSize = this->ComputeImageSize(this->Header->Width, this->Header->Height, uiMipmaps, this->Header->ImageFormat) * uiFrames * uiFaces;
			this->lpImageData = new vlByte[this->uiImageBufferSize];

			//vlByte *lpImageData = new vlByte[this->ComputeImageSize(this->Header->Width, this->Header->Height, 1, IMAGE_FORMAT_RGBA8888)];

			for(vlUInt i = 0; i < uiFrames; i++)
			{
				for(vlUInt j = 0; j < uiFaces; j++)
				{
					for(vlUInt k = 0; k < uiSlices; k++)
					{
						for(vlUInt l = 0; l < uiMipmaps; l++)
						{
							vlUInt uiMipmapWidth, uiMipmapHeight, uiMipmapDepth;
							this->ComputeMipmapDimensions(this->Header->Width, this->Header->Height, 1, l, uiMipmapWidth, uiMipmapHeight, uiMipmapDepth);

							//this->ConvertToRGBA8888(VTFFile.GetData(i, j, k, l), lpImageData, uiMipmapWidth, uiMipmapHeight, VTFFile.GetFormat());
							//this->ConvertFromRGBA8888(lpImageData, this->GetData(i, j, k, l), uiMipmapWidth, uiMipmapHeight, this->GetFormat());
							this->Convert(VTFFile.GetData(i, j, k, l), this->GetData(i, j, k, l), uiMipmapWidth, uiMipmapHeight, VTFFile.GetFormat(), this->GetFormat(), &this->ConvertOptions, &this->Error);
						}
					}
				}
			}

			//delete []lpImageData;
		}

		// Convert thumbnail data.
		if(VTFFile.GetHasThumbnail())
		{
			this->uiThumbnailBufferSize = VTFFile.uiThumbnailBufferSize;
			this->lpThumbnailImageData = new vlByte[this->uiThumbnailBufferSize];
			memcpy(this->lpThumbnailImageData, VTFFile.lpThumbnailImageData, this->uiThumbnailBufferSize);
		}
	}
}

// Class deconstruction
// ------------------
CVTFFile::~CVTFFile()
{
	this->Destroy();
}

const vlChar *CVTFFile::GetLastError() const
{
	return this->Error.Get();
}

Diagnostics::CError &CVTFFile::GetError() const
{
	return this->Error;
}

vlVoid CVTFFile::GetDefaultConvertOptions(SVTFConvertOptions &ConvertOptions)
{
	ConvertOptions.sLuminanceWeightR = 0.299f;
	ConvertOptions.sLuminanceWeightG = 0.587f;
	ConvertOptions.sLuminanceWeightB = 0.114f;

	ConvertOptions.uiBlueScreenMaskR = 0x0000;
	ConvertOptions.uiBlueScreenMaskG = 0x0000;
	ConvertOptions.uiBlueScreenMaskB = 0xffff;

	ConvertOptions.uiBlueScreenClearR = 0x0000;
	ConvertOptions.uiBlueScreenClearG = 0x0000;
	ConvertOptions.uiBlueScreenClearB = 0x0000;

	ConvertOptions.sFP16HDRExposure = 2.0f;
}

const SVTFConvertOptions &CVTFFile::GetConvertOptions() const
{
	return this->ConvertOptions;
}

vlVoid CVTFFile::SetConvertOptions(const SVTFConvertOptions &ConvertOptions)
{
	this->ConvertOptions = ConvertOptions;
}

vlVoid CVTFFile::SetProc(VLProc Proc, vlVoid *pProc)
{
	this->Procs.Set(Proc, pProc);
}

vlVoid *CVTFFile::GetProc(VLProc Proc) const
{
	return this->Procs.Get(Proc);
}

//
// Create()
// Creates a VTF file of the specified format and size.  Image data and other
// options must be set after creation.  Essential format flags are automatically
// generated.
//
vlBool CVTFFile::Create(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, VTFImageFormat ImageFormat, vlBool bThumbnail, vlBool bMipmaps, vlBool bNullImageData)
{
	this->Destroy();

	//
	// Check options.
	//

	if(uiWidth == 0 || uiWidth > 0xffff)
	{
		this->Error.SetFormatted("Invalid image width %u.  Width must be nonzero and no greater than %u.", uiWidth, 0xffff);
		return vlFalse;
	}

	if(uiHeight == 0 || uiHeight > 0xffff)
	{
		this->Error.SetFormatted("Invalid image height %u.  Height must be nonzero and no greater than %u.", uiHeight, 0xffff);
		return vlFalse;
	}

	if(uiSlices == 0 || uiSlices > 0xffff)
	{
		this->Error.SetFormatted("Invalid image depth %u.  Depth must be nonzero and no greater than %u.", uiSlices, 0xffff);
		return vlFalse;
	}

	if(ImageFormat <= IMAGE_FORMAT_NONE || ImageFormat >= IMAGE_FORMAT_COUNT)
	{
		this->Error.Set("Invalid image format.");
		return vlFalse;
	}

	if(!this->GetImageFormatInfo(ImageFormat).bIsSupported)
	{
		this->Error.Set("Image format not supported.");
		return vlFalse;
	}

	// block compressed formats
	if(this->GetImageFormatInfo(ImageFormat).bIsCompressed
		&& ((uiWidth > 4 && (uiWidth % 4) != 0) || (uiHeight > 4 && (uiHeight % 4) != 0)))
	{
		this->Error.SetFormatted("Invalid image size %ux%u.  Compressed formats require dimensions that are a multiple of four.", uiWidth, uiHeight);
		return vlFalse;
	}

	if(uiFrames < 1 || uiFrames > 0xffff)
	{
		this->Error.SetFormatted("Invalid image frame count %u.", uiFrames);
		return vlFalse;
	}

	if(uiFaces != 1 && uiFaces != 6 && uiFaces != 7)
	{
		this->Error.SetFormatted("Invalid image face count %u.", uiFaces);
		return vlFalse;
	}

	if(uiFaces != 1 && uiFaces != 6 && VTF_MINOR_VERSION_DEFAULT >= VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP)
	{
		this->Error.SetFormatted("Invalid image face count %u for version %d.%d.", uiFaces, VTF_MAJOR_VERSION, VTF_MINOR_VERSION_DEFAULT);
		return vlFalse;
	}

	// Note: Valve informs us that animated enviroment maps ARE possible.

	// A image cannot have multiple frames and faces.
	// Logic: StartFrame is used as a flag when the texture is a TEXTUREFLAGS_ENVMAP.
	//if(uiFrames != 1 && uiFaces != 1)
	//{
	//	this->Error.Set("Invalid image frame and face count.  An image cannot have multiple frames and faces.");
	//	return vlFalse;
	//}

	//
	// Generate header.
	//

	this->Header = new SVTFHeader;
	memset(this->Header, 0, sizeof(SVTFHeader));

	strcpy(this->Header->TypeString, "VTF");
	this->Header->Version[0] = VTF_MAJOR_VERSION;
	this->Header->Version[1] = VTF_MINOR_VERSION_DEFAULT;
	this->Header->HeaderSize = 0;
	this->Header->Width = (vlShort)uiWidth;
	this->Header->Height = (vlShort)uiHeight;
	this->Header->Flags = (this->GetImageFormatInfo(ImageFormat).uiAlphaBitsPerPixel == 1 ? TEXTUREFLAGS_ONEBITALPHA : 0)
							| (this->GetImageFormatInfo(ImageFormat).uiAlphaBitsPerPixel > 1 ? TEXTUREFLAGS_EIGHTBITALPHA : 0)
							| (uiFaces == 1 ? 0 : TEXTUREFLAGS_ENVMAP)
							| (bMipmaps ? 0 : TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD);
	this->Header->Frames = (vlShort)uiFrames;
	this->Header->StartFrame = uiFaces != 6 || VTF_MINOR_VERSION_DEFAULT >= VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP ? 0 : 0xffff;
	this->Header->Reflectivity[0] = 1.0f;
	this->Header->Reflectivity[1] = 1.0f;
	this->Header->Reflectivity[2] = 1.0f;
	this->Header->BumpScale = 1.0f;
	this->Header->ImageFormat = ImageFormat;
	this->Header->MipCount = bMipmaps ? (vlByte)this->ComputeMipmapCount(uiWidth, uiHeight, uiSlices) : 1;
	this->Header->Depth = (vlShort)uiSlices;
	this->Header->ResourceCount = 0;

	//
	// Generate thumbnail.
	//

	if(bThumbnail)
	{
		// Note: Valve informs us that DXT1 is the correct format.

		//  The format DXT1 was observed in almost every official .vtf file.
		this->Header->LowResImageFormat = IMAGE_FORMAT_DXT1;

		// Note: Valve informs us that the below is the right dimensions.

		// Find a thumbnail width and height (the first width and height <= 16 pixels).
		// The value 16 was observed in almost every official .vtf file.

		vlUInt uiThumbnailWidth = this->Header->Width, uiThumbnailHeight = this->Header->Height;

		while(vlTrue)
		{
			if(uiThumbnailWidth <= 16 && uiThumbnailHeight <= 16)
			{
				break;
			}

			uiThumbnailWidth >>= 1;
			uiThumbnailHeight >>= 1;

			if(uiThumbnailWidth < 1)
				uiThumbnailWidth = 1;

			if(uiThumbnailHeight < 1)
				uiThumbnailHeight = 1;
		}

		this->Header->LowResImageWidth = (vlByte)uiThumbnailWidth;
		this->Header->LowResImageHeight = (vlByte)uiThumbnailHeight;

		this->uiThumbnailBufferSize = this->ComputeImageSize(this->Header->LowResImageWidth, this->Header->LowResImageHeight, 1, this->Header->LowResImageFormat);
		this->lpThumbnailImageData = new vlByte[this->uiThumbnailBufferSize];

		this->Header->Resources[this->Header->ResourceCount++].Type = VTF_LEGACY_RSRC_LOW_RES_IMAGE;
	}
	else
	{
		this->Header->LowResImageFormat = IMAGE_FORMAT_NONE;
		this->Header->LowResImageWidth = 0;
		this->Header->LowResImageHeight = 0;

		this->uiThumbnailBufferSize = 0;
		this->lpThumbnailImageData = 0;
	}

	//
	// Generate image.
	//

	this->uiImageBufferSize = this->ComputeImageSize(this->Header->Width, this->Header->Height, this->Header->Depth, this->Header->MipCount, this->Header->ImageFormat) * uiFrames * uiFaces;
	this->lpImageData = new vlByte[this->uiImageBufferSize];

	this->Header->Resources[this->Header->ResourceCount++].Type = VTF_LEGACY_RSRC_IMAGE;

	//
	// Null image data.
	//

	if(bNullImageData)
	{
		memset(this->lpThumbnailImageData, 0, this->uiThumbnailBufferSize);
		memset(this->lpImageData, 0, this->uiImageBufferSize);
	}

	this->ComputeResources();

	return vlTrue;
}

//
// Create()
// Creates a VTF file of the specified format and size using the provided image RGBA data.
// Can also generate mipmaps and a thumbnail.  Recommended function for high level single
// face/frame VTF file creation.
//
vlBool CVTFFile::Create(vlUInt uiWidth, vlUInt uiHeight, vlByte *lpImageDataRGBA8888, const SVTFCreateOptions &VTFCreateOptions)
{
	return this->Create(uiWidth, uiHeight, 1, 1, 1, &lpImageDataRGBA8888, VTFCreateOptions);
}

// Compressonator isn't thread safe :(
static std::mutex CompressonatorMutex;

static CMP_FORMAT GetCMPFormat( VTFImageFormat imageFormat, bool bDXT5GA )
{
	if ( bDXT5GA )
		return CMP_FORMAT_ATI2N_DXT5;

	switch ( imageFormat )
	{
	case IMAGE_FORMAT_BGR888:			return CMP_FORMAT_BGR_888;
	case IMAGE_FORMAT_RGB888:			return CMP_FORMAT_RGB_888;
	case IMAGE_FORMAT_RGBA8888:			return CMP_FORMAT_RGBA_8888;
	case IMAGE_FORMAT_BGRA8888:			return CMP_FORMAT_BGRA_8888;

	case IMAGE_FORMAT_DXT1_ONEBITALPHA:	return CMP_FORMAT_DXT1;
	case IMAGE_FORMAT_DXT1:				return CMP_FORMAT_DXT1;
	case IMAGE_FORMAT_DXT3:				return CMP_FORMAT_DXT3;
	case IMAGE_FORMAT_DXT5:				return CMP_FORMAT_DXT5;
	case IMAGE_FORMAT_ATI1N:			return CMP_FORMAT_ATI1N;
	case IMAGE_FORMAT_ATI2N:			return CMP_FORMAT_ATI2N;
	case IMAGE_FORMAT_BC4:				return CMP_FORMAT_BC4;
	case IMAGE_FORMAT_BC5:				return CMP_FORMAT_BC5;
	case IMAGE_FORMAT_BC7:				return CMP_FORMAT_BC7;
	case IMAGE_FORMAT_BC6H:				return CMP_FORMAT_BC6H_SF;
	case IMAGE_FORMAT_BC6H_UNSIGNED:	return CMP_FORMAT_BC6H;

	default:							return CMP_FORMAT_Unknown;
	}
}

// BC6H stores half floats, so it has to be compressed from (and decompressed to)
// an uncompressed HDR format rather than the usual RGBA8888
static VTFImageFormat GetUncompressedFormat( VTFImageFormat CompressedFormat )
{
	return ( CompressedFormat == IMAGE_FORMAT_BC6H || CompressedFormat == IMAGE_FORMAT_BC6H_UNSIGNED ) ? IMAGE_FORMAT_RGBA16161616F : IMAGE_FORMAT_RGBA8888;
}

static const char *GetCMPErrorString( CMP_ERROR error )
{
	switch ( error )
	{
		case CMP_OK:		                        return "Ok.";
		case CMP_ABORTED:                           return "The conversion was aborted.";
		case CMP_ERR_INVALID_SOURCE_TEXTURE:        return "The source texture is invalid.";
		case CMP_ERR_INVALID_DEST_TEXTURE:          return "The destination texture is invalid.";
		case CMP_ERR_UNSUPPORTED_SOURCE_FORMAT:     return "The source format is not a supported format.";
		case CMP_ERR_UNSUPPORTED_DEST_FORMAT:       return "The destination format is not a supported format.";
		case CMP_ERR_UNSUPPORTED_GPU_ASTC_DECODE:   return "The gpu hardware is not supported.";
		case CMP_ERR_UNSUPPORTED_GPU_BASIS_DECODE:  return "The gpu hardware is not supported.";
		case CMP_ERR_SIZE_MISMATCH:                 return "The source and destination texture sizes do not match.";
		case CMP_ERR_UNABLE_TO_INIT_CODEC:          return "Compressonator was unable to initialize the codec needed for conversion.";
		case CMP_ERR_UNABLE_TO_INIT_DECOMPRESSLIB:  return "GPU_Decode Lib was unable to initialize the codec needed for decompression .";
		case CMP_ERR_UNABLE_TO_INIT_COMPUTELIB:     return "Compute Lib was unable to initialize the codec needed for compression.";
		case CMP_ERR_CMP_DESTINATION:               return "Error in compressing destination texture";
		case CMP_ERR_MEM_ALLOC_FOR_MIPSET:          return "Memory Error: allocating MIPSet compression level data buffer";
		case CMP_ERR_UNKNOWN_DESTINATION_FORMAT:    return "The destination Codec Type is unknown! In SDK refer to GetCodecType()";
		case CMP_ERR_FAILED_HOST_SETUP:             return "Failed to setup Host for processing";
		case CMP_ERR_PLUGIN_FILE_NOT_FOUND:         return "The required plugin library was not found";
		case CMP_ERR_UNABLE_TO_LOAD_FILE:           return "The requested file was not loaded";
		case CMP_ERR_UNABLE_TO_CREATE_ENCODER:      return "Request to create an encoder failed";
		case CMP_ERR_UNABLE_TO_LOAD_ENCODER:        return "Unable to load an encode library";
		case CMP_ERR_NOSHADER_CODE_DEFINED:         return "No shader code is available for the requested framework";
		case CMP_ERR_GPU_DOESNOT_SUPPORT_COMPUTE:   return "The GPU device selected does not support compute";
		case CMP_ERR_NOPERFSTATS:                   return "No Performance Stats are available";
		case CMP_ERR_GPU_DOESNOT_SUPPORT_CMP_EXT:   return "The GPU does not support the requested compression extension!";
		case CMP_ERR_GAMMA_OUTOFRANGE:              return "Gamma value set for processing is out of range";
		case CMP_ERR_PLUGIN_SHAREDIO_NOT_SET:       return "The plugin C_PluginSetSharedIO call was not set and is required for this plugin to operate";
		case CMP_ERR_UNABLE_TO_INIT_D3DX:           return "Unable to initialize DirectX SDK or get a specific DX API";
		default:
		case CMP_ERR_GENERIC:                       return "An unknown error occurred.";
	}
}

//
// Create()
// Creates a VTF file of the specified format and size using the provided image RGBA data.
// Can also generate mipmaps and a thumbnail.  Recommended function for high level multiple
// face/frame VTF file creation.
//
vlBool CVTFFile::Create(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, vlByte **lpImageDataRGBA8888, const SVTFCreateOptions &VTFCreateOptions)
{
	return this->Create(uiWidth, uiHeight, uiFrames, uiFaces, uiSlices, lpImageDataRGBA8888, VTFCreateOptions, IMAGE_FORMAT_RGBA8888);
}

vlBool CVTFFile::Create(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiFrames, vlUInt uiFaces, vlUInt uiSlices, vlByte **lpImageDataRGBA8888, const SVTFCreateOptions &VTFCreateOptions, VTFImageFormat SourceFormat)
{
	if(SourceFormat != IMAGE_FORMAT_RGBA8888 && SourceFormat != IMAGE_FORMAT_RGBA32323232F)
	{
		this->Error.Set("Source image data must be in RGBA8888 or RGBA32323232F format.");
		return vlFalse;
	}

	const vlBool bFloatSource = SourceFormat == IMAGE_FORMAT_RGBA32323232F;

	vlUInt uiCount = 0;
	if(uiFrames > uiCount)
		uiCount = uiFrames;
	if(uiFaces > uiCount)
		uiCount = uiFaces;
	if(uiSlices > uiCount)
		uiCount = uiSlices;
	vlByte **lpNewImageDataRGBA8888 = 0;

	if((uiFrames == 1 && uiFaces > 1 && uiSlices > 1) || (uiFrames > 1 && uiFaces == 1 && uiSlices > 1) || (uiFrames > 1 && uiFaces > 1 && uiSlices == 1))
	{
		this->Error.Set("Invalid image frame, face and slice count combination.  Function does not support images with any combination of multiple frames or faces or slices.");
		return vlFalse;
	}

	if(VTFCreateOptions.uiVersion[0] != VTF_MAJOR_VERSION || (VTFCreateOptions.uiVersion[1] < 0 || VTFCreateOptions.uiVersion[1] > VTF_MINOR_VERSION))
	{
		this->Error.SetFormatted("File version %u.%u does not match %d.%d to %d.%d.", VTFCreateOptions.uiVersion[0], VTFCreateOptions.uiVersion[1], VTF_MAJOR_VERSION, 0, VTF_MAJOR_VERSION, VTF_MINOR_VERSION);
		return vlFalse;
	}

	if(VTFCreateOptions.uiVersion[0] == VTF_MAJOR_VERSION && VTFCreateOptions.uiVersion[1] < VTF_MINOR_VERSION_MIN_VOLUME && uiSlices > 1)
	{
		this->Error.SetFormatted("Volume textures are only supported in version %d.%d and up.", VTF_MAJOR_VERSION, VTF_MINOR_VERSION_MIN_VOLUME);
		return vlFalse;
	}

	if(VTFCreateOptions.uiVersion[0] == VTF_MAJOR_VERSION && VTFCreateOptions.uiVersion[1] < VTF_MINOR_VERSION_MIN_SPHERE_MAP && uiFaces == 7)
	{
		this->Error.SetFormatted("Sphere maps are only supported in version %d.%d and up.", VTF_MAJOR_VERSION, VTF_MINOR_VERSION_MIN_SPHERE_MAP);
		return vlFalse;
	}

	vlBool bSphereMap = VTFCreateOptions.bSphereMap && uiFaces == 6;

	if(bSphereMap && VTFCreateOptions.uiVersion[0] == VTF_MAJOR_VERSION
		&& (VTFCreateOptions.uiVersion[1] < VTF_MINOR_VERSION_MIN_SPHERE_MAP
			|| VTFCreateOptions.uiVersion[1] >= VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP))
	{
		bSphereMap = vlFalse;
	}

	if(VTFCreateOptions.bMipmaps && uiSlices > 1)
	{
		this->Error.Set("Mipmap generation for depth textures is not supported.");
		return vlFalse;
	}

	try
	{
		if(VTFCreateOptions.bResize)
		{
			vlUInt uiNewWidth = uiWidth;
			vlUInt uiNewHeight = uiHeight;

			switch(VTFCreateOptions.ResizeMethod)
			{
			case RESIZE_NEAREST_POWER2:
			case RESIZE_BIGGEST_POWER2:
			case RESIZE_SMALLEST_POWER2:
			case RESIZE_NEAREST_MULTIPLE4:
			case RESIZE_BIGGEST_MULTIPLE4:
			case RESIZE_SMALLEST_MULTIPLE4:
				uiNewWidth = this->ComputeResizedDimension(uiWidth, VTFCreateOptions.ResizeMethod);
				uiNewHeight = this->ComputeResizedDimension(uiHeight, VTFCreateOptions.ResizeMethod);

				if(VTFCreateOptions.bResizeClamp)
				{
					if(VTFCreateOptions.bResizeClampAspect)
					{
						// Halve both dimensions together so the aspect ratio is preserved.
						while((uiNewWidth > VTFCreateOptions.uiResizeClampWidth && uiNewWidth > 1) ||
							  (uiNewHeight > VTFCreateOptions.uiResizeClampHeight && uiNewHeight > 1))
						{
							if(uiNewWidth > 1)
							{
								uiNewWidth /= 2;
							}

							if(uiNewHeight > 1)
							{
								uiNewHeight /= 2;
							}
						}

						if(VTFCreateOptions.ResizeMethod == RESIZE_NEAREST_MULTIPLE4 ||
						   VTFCreateOptions.ResizeMethod == RESIZE_BIGGEST_MULTIPLE4 ||
						   VTFCreateOptions.ResizeMethod == RESIZE_SMALLEST_MULTIPLE4)
						{
							// Halving can break the multiple of four alignment; round back down.
							uiNewWidth = uiNewWidth < 4 ? 4 : uiNewWidth - (uiNewWidth % 4);
							uiNewHeight = uiNewHeight < 4 ? 4 : uiNewHeight - (uiNewHeight % 4);
						}
					}
					else
					{
						if(uiNewWidth > VTFCreateOptions.uiResizeClampWidth)
						{
							uiNewWidth = VTFCreateOptions.uiResizeClampWidth;
						}

						if(uiNewHeight > VTFCreateOptions.uiResizeClampHeight)
						{
							uiNewHeight = VTFCreateOptions.uiResizeClampHeight;
						}
					}
				}
				break;
			case RESIZE_SET:
				uiNewWidth = VTFCreateOptions.uiResizeWidth;
				uiNewHeight = VTFCreateOptions.uiResizeHeight;
				break;
			}

			// Resize the input.
			if(uiWidth != uiNewWidth || uiHeight != uiNewHeight)
			{
				lpNewImageDataRGBA8888 = new vlByte *[uiCount];
				memset(lpNewImageDataRGBA8888, 0, uiCount * sizeof(vlByte *));

				for(vlUInt i = 0; i < uiCount; i++)
				{
					lpNewImageDataRGBA8888[i] = new vlByte[this->ComputeImageSize(uiNewWidth, uiNewHeight, 1, SourceFormat)];

					vlBool bResized;
					if(bFloatSource)
					{
						bResized = this->ResizeRGBA32F(
							(vlSingle *)lpImageDataRGBA8888[i],
							(vlSingle *)lpNewImageDataRGBA8888[i],
							uiWidth,
							uiHeight,
							uiNewWidth,
							uiNewHeight,
							VTFCreateOptions.ResizeFilter,
							&this->Error);
					}
					else
					{
						bResized = this->Resize(lpImageDataRGBA8888[i],
							lpNewImageDataRGBA8888[i],
							uiWidth,
							uiHeight,
							uiNewWidth,
							uiNewHeight,
							VTFCreateOptions.ResizeFilter,
							VTFCreateOptions.bSRGB,
							&this->Error);
					}

					if(!bResized)
					{
						throw 0;
					}

					if(VTFCreateOptions.bNormalMap)
					{
						if(bFloatSource)
						{
							CVTFFile::NormalizeRGBA32F((vlSingle *)lpNewImageDataRGBA8888[i], uiNewWidth, uiNewHeight);
						}
						else
						{
							CVTFFile::Normalize(lpNewImageDataRGBA8888[i], uiNewWidth, uiNewHeight);
						}
					}
				}

				uiWidth = uiNewWidth;
				uiHeight = uiNewHeight;

				lpImageDataRGBA8888 = lpNewImageDataRGBA8888;
			}
		}

		// Create image (allocate and setup structures).
		if(!this->Create(uiWidth, uiHeight, uiFrames, uiFaces + (bSphereMap ? 1 : 0), uiSlices, VTFCreateOptions.ImageFormat, VTFCreateOptions.bThumbnail, VTFCreateOptions.bMipmaps, vlFalse))
		{
			throw 0;
		}

		// Update version, for the current versions with the current checking this should be sufficient.
		this->Header->Version[0] = VTFCreateOptions.uiVersion[0];
		this->Header->Version[1] = VTFCreateOptions.uiVersion[1];

		if(this->GetSupportsAuxCompression() && VTFCreateOptions.sAuxCompressionLevel != VTF_AUX_COMPRESSION_LEVEL_NONE)
		{
			if(!this->SetAuxCompressionMethod(VTFCreateOptions.sAuxCompressionMethod) || !this->SetAuxCompressionLevel(VTFCreateOptions.sAuxCompressionLevel))
			{
				throw 0;
			}
		}

		this->ComputeResources();

		// Do gamma correction.
		if(VTFCreateOptions.bGammaCorrection)
		{
			for(vlUInt i = 0; i < uiFrames; i++)
			{
				for(vlUInt j = 0; j < uiFaces; j++)
				{
					for(vlUInt k = 0; k < uiSlices; k++)
					{
						if(bFloatSource)
						{
							this->CorrectImageGammaRGBA32F((vlSingle *)lpImageDataRGBA8888[i + j + k], this->Header->Width, this->Header->Height, VTFCreateOptions.sGammaCorrection);
						}
						else
						{
							this->CorrectImageGamma(lpImageDataRGBA8888[i + j + k], this->Header->Width, this->Header->Height, VTFCreateOptions.sGammaCorrection);
						}
					}
				}
			}
		}

		// Generate mipmaps off source image.
		if(VTFCreateOptions.bMipmaps && this->Header->MipCount != 1)
		{
			auto temp = std::vector<vlByte>(this->ComputeImageSize(this->Header->Width, this->Header->Height, 1, SourceFormat));

			for(vlUInt i = 0; i < uiFrames; i++)
			{
				for(vlUInt j = 0; j < uiFaces; j++)
				{
					for(vlUInt k = 0; k < uiSlices; k++)
					{
						vlByte* pSource = lpImageDataRGBA8888[i + j + k];

						if(!this->Convert(pSource, this->GetData(i, j, k, 0), this->Header->Width, this->Header->Height, SourceFormat, this->Header->ImageFormat, &this->ConvertOptions, &this->Error))
						{
							throw 0;
						}

						for (vlUInt m = 1; m < this->Header->MipCount; m++)
						{
							vlUShort usWidth  = std::max<vlUInt>(1u, this->Header->Width  >> m);
							vlUShort usHeight = std::max<vlUInt>(1u, this->Header->Height >> m);

							vlBool bResized;
							if(bFloatSource)
							{
								bResized = CVTFFile::ResizeRGBA32F(
									(vlSingle *)pSource, (vlSingle *)temp.data(),
									this->Header->Width, this->Header->Height,
									usWidth, usHeight,
									VTFCreateOptions.MipmapFilter, &this->Error);
							}
							else
							{
								bResized = CVTFFile::Resize(
									pSource, temp.data(),
									this->Header->Width, this->Header->Height,
									usWidth, usHeight,
									VTFCreateOptions.MipmapFilter, VTFCreateOptions.bSRGB, &this->Error);
							}

							if(!bResized)
							{
								throw 0;
							}

							if(VTFCreateOptions.bNormalMap)
							{
								if(bFloatSource)
								{
									CVTFFile::NormalizeRGBA32F((vlSingle *)temp.data(), usWidth, usHeight);
								}
								else
								{
									CVTFFile::Normalize(temp.data(), usWidth, usHeight);
								}
							}

							if (!this->Convert(temp.data(), this->GetData(i, j, k, m), usWidth, usHeight, SourceFormat, this->Header->ImageFormat, &this->ConvertOptions, &this->Error))
							{
								throw 0;
							}
						}
					}
				}
			}
		}
		else
		{
			for(vlUInt i = 0; i < uiFrames; i++)
			{
				for(vlUInt j = 0; j < uiFaces; j++)
				{
					for(vlUInt k = 0; k < uiSlices; k++)
					{
						if(!this->Convert(lpImageDataRGBA8888[i + j + k], this->GetData(i, j, k, 0), this->Header->Width, this->Header->Height, SourceFormat, this->Header->ImageFormat, &this->ConvertOptions, &this->Error))
						{
							throw 0;
						}
					}
				}
			}
		}

		// Generate thumbnail off mipmaps.
		if(VTFCreateOptions.bThumbnail)
		{
			if(!this->GenerateThumbnail(VTFCreateOptions.bSRGB))
			{
				throw 0;
			}
		}

		if(bSphereMap)
		{
			if(!this->GenerateSphereMap())
			{
				throw 0;
			}
		}

		if(VTFCreateOptions.bReflectivity)
		{
			this->Header->Reflectivity[0] = 0.0f;
			this->Header->Reflectivity[1] = 0.0f;
			this->Header->Reflectivity[2] = 0.0f;

			for(vlUInt i = 0; i < uiFrames; i++)
			{
				for(vlUInt j = 0; j < uiFaces; j++)
				{
					for(vlUInt k = 0; k < uiSlices; k++)
					{
						vlSingle sX, sY, sZ;

						if(bFloatSource)
						{
							this->ComputeImageReflectivityRGBA32F((vlSingle *)lpImageDataRGBA8888[i + j + k], uiWidth, uiHeight, sX, sY, sZ);
						}
						else
						{
							this->ComputeImageReflectivity(lpImageDataRGBA8888[i + j + k], uiWidth, uiHeight, sX, sY, sZ);
						}

						this->Header->Reflectivity[0] += sX;
						this->Header->Reflectivity[1] += sY;
						this->Header->Reflectivity[2] += sZ;
					}
				}
			}

			vlSingle sInverse = 1.0f / (vlSingle)(uiFrames * uiFaces * uiSlices);

			this->Header->Reflectivity[0] *= sInverse;
			this->Header->Reflectivity[1] *= sInverse;
			this->Header->Reflectivity[2] *= sInverse;
		}
		else
		{
			this->SetReflectivity(VTFCreateOptions.sReflectivity[0], VTFCreateOptions.sReflectivity[1], VTFCreateOptions.sReflectivity[2]);
		}

		// Set the flags, call SetFlag() to make sure we don't set anything we shouldn't.
		for(vlUInt i = 0, uiFlag = 0x00000001; i < TEXTUREFLAGS_COUNT; i++, uiFlag <<= 1)
		{
			if(VTFCreateOptions.uiFlags & uiFlag)
			{
				this->SetFlag((VTFImageFlag)uiFlag, vlTrue);
			}
		}
		this->SetStartFrame(VTFCreateOptions.uiStartFrame);
		this->SetBumpmapScale(VTFCreateOptions.sBumpScale);

		// The engine does not load DXT1_ONEBITALPHA textures correctly
		// but it does handle plain DXT1 with the one bit alpha flag set
		if(this->Header->ImageFormat == IMAGE_FORMAT_DXT1_ONEBITALPHA)
		{
			this->Header->ImageFormat = IMAGE_FORMAT_DXT1;
			this->Header->Flags |= TEXTUREFLAGS_ONEBITALPHA;
		}

		return vlTrue;
	}
	catch(...)
	{
		if(lpNewImageDataRGBA8888 != 0)
		{
			for(vlUInt i = 0; i < uiCount; i++)
			{
				delete []lpNewImageDataRGBA8888[i];
			}
			delete []lpNewImageDataRGBA8888;
		}

		this->Destroy();

		return vlFalse;
	}
}

//
// Destroy()
// Frees all resources associated with the curret image.
//
vlVoid CVTFFile::Destroy()
{
	if(this->Header != 0)
	{
		vlUInt uiResourceCount = this->Header->ResourceCount;
		if(uiResourceCount > VTF_RSRC_MAX_DICTIONARY_ENTRIES)
			uiResourceCount = VTF_RSRC_MAX_DICTIONARY_ENTRIES;

		for(vlUInt i = 0; i < uiResourceCount; i++)
		{
			delete []this->Header->Data[i].Data;
		}
	}

	delete this->Header;
	this->Header = 0;

	this->uiImageBufferSize = 0;
	delete []this->lpImageData;
	this->lpImageData= 0;

	this->uiThumbnailBufferSize = 0;
	delete []this->lpThumbnailImageData;
	this->lpThumbnailImageData = 0;

	this->sAuxCompressionLevel = VTF_AUX_COMPRESSION_LEVEL_NONE;
	this->sAuxCompressionMethod = AUX_COMPRESSION_METHOD_DEFLATE;

	this->DestroyAuxCompression();
}

//
// DestroyAuxCompression()
// Throws away the cached compressed copy of the image data.
//
vlVoid CVTFFile::DestroyAuxCompression()
{
	this->uiAuxCompressedBufferSize = 0;
	delete []this->lpAuxCompressedData;
	this->lpAuxCompressedData = 0;

	this->uiAuxCompressionInfoSize = 0;
	delete []this->lpAuxCompressionInfo;
	this->lpAuxCompressionInfo = 0;
}

//
// ComputeAuxCompression()
// Compresses each mipmap/frame/face chunk of the image data separately and builds the matching AXC resource payload.
// Chunks are visited in the order they appear in the file: smallest mipmap first, then frame, then face.
// All slices of a 3D texture are compressed as one chunk.
//
vlBool CVTFFile::ComputeAuxCompression(vlBool bForce)
{
	if(!this->GetSupportsAuxCompression() || this->sAuxCompressionLevel == VTF_AUX_COMPRESSION_LEVEL_NONE || !this->GetHasImage())
	{
		this->DestroyAuxCompression();
		return vlFalse;
	}

	if(!bForce && this->lpAuxCompressedData != 0)
	{
		return vlTrue;
	}

	this->DestroyAuxCompression();

	vlUInt uiFrameCount = this->GetFrameCount();
	vlUInt uiFaceCount = this->GetFaceCount();
	vlUInt uiMipmapCount = this->GetMipmapCount();
	vlUInt uiChunkCount = uiMipmapCount * uiFrameCount * uiFaceCount;

	vlUInt uiBound = 0;
	for(vlInt i = (vlInt)uiMipmapCount - 1; i >= 0; i--)
	{
		vlUInt uiChunkSize = this->ComputeMipmapSize(this->Header->Width, this->Header->Height, this->Header->Depth, (vlUInt)i, this->Header->ImageFormat);

		uiBound += (vlUInt)(this->sAuxCompressionMethod == AUX_COMPRESSION_METHOD_ZSTD
			? ZSTD_compressBound(uiChunkSize)
			: mz_compressBound(uiChunkSize)) * uiFrameCount * uiFaceCount;
	}

	vlByte *lpCompressedData = new vlByte[uiBound];
	vlUInt *lpSizes = new vlUInt[uiChunkCount];

	vlUInt uiSourceOffset = 0, uiDestOffset = 0, uiChunk = 0;
	vlBool bResult = vlTrue;

	for(vlInt i = (vlInt)uiMipmapCount - 1; i >= 0 && bResult; i--)
	{
		vlUInt uiChunkSize = this->ComputeMipmapSize(this->Header->Width, this->Header->Height, this->Header->Depth, (vlUInt)i, this->Header->ImageFormat);

		for(vlUInt j = 0; j < uiFrameCount && bResult; j++)
		{
			for(vlUInt k = 0; k < uiFaceCount && bResult; k++, uiChunk++)
			{
				vlUInt uiCompressedSize = 0;

				switch(this->sAuxCompressionMethod)
				{
				case AUX_COMPRESSION_METHOD_ZSTD:
					{
						vlShort sLevel = this->sAuxCompressionLevel < 0 ? 6 : this->sAuxCompressionLevel;
						size_t uiResult = ZSTD_compress(lpCompressedData + uiDestOffset, uiBound - uiDestOffset, this->lpImageData + uiSourceOffset, uiChunkSize, sLevel);
						if(ZSTD_isError(uiResult))
						{
							this->Error.SetFormatted("Error compressing image data with Zstandard: %s.", ZSTD_getErrorName(uiResult));
							bResult = vlFalse;
						}
						else
						{
							uiCompressedSize = (vlUInt)uiResult;
						}
					}
					break;
				case AUX_COMPRESSION_METHOD_DEFLATE:
					{
						mz_ulong uiResult = (mz_ulong)(uiBound - uiDestOffset);
						if(mz_compress2(lpCompressedData + uiDestOffset, &uiResult, this->lpImageData + uiSourceOffset, uiChunkSize, this->sAuxCompressionLevel) != MZ_OK)
						{
							this->Error.Set("Error compressing image data with deflate.");
							bResult = vlFalse;
						}
						else
						{
							uiCompressedSize = (vlUInt)uiResult;
						}
					}
					break;
				default:
					this->Error.SetFormatted("Unsupported auxiliary compression method %d.", this->sAuxCompressionMethod);
					bResult = vlFalse;
					break;
				}

				if(bResult)
				{
					lpSizes[uiChunk] = uiCompressedSize;
					uiDestOffset += uiCompressedSize;
					uiSourceOffset += uiChunkSize;
				}
			}
		}
	}

	if(!bResult)
	{
		delete []lpCompressedData;
		delete []lpSizes;
		return vlFalse;
	}

	this->uiAuxCompressedBufferSize = uiDestOffset;
	this->lpAuxCompressedData = lpCompressedData;

	this->uiAuxCompressionInfoSize = sizeof(SVTFAuxCompressionInfoHeader) + uiChunkCount * sizeof(vlUInt);
	this->lpAuxCompressionInfo = new vlByte[this->uiAuxCompressionInfoSize];

	SVTFAuxCompressionInfoHeader *Info = (SVTFAuxCompressionInfoHeader *)this->lpAuxCompressionInfo;
	Info->Level = this->sAuxCompressionLevel;
	Info->Method = this->sAuxCompressionMethod;
	memcpy(this->lpAuxCompressionInfo + sizeof(SVTFAuxCompressionInfoHeader), lpSizes, uiChunkCount * sizeof(vlUInt));

	delete []lpSizes;

	return vlTrue;
}

//
// DecompressAuxData()
// Expands aux compressed image data read from a file into lpDest.
// The compressed chunk sizes come from the AXC resource payload described by lpInfo.
//
static vlBool DecompressAuxData(const CVTFFile *VTFFile, const vlByte *lpSource, vlUInt uiSourceSize, vlByte *lpDest, vlUInt uiDestSize, const vlByte *lpInfo, vlUInt uiInfoSize, vlShort sMethod)
{
	Diagnostics::CError &Error = VTFFile->GetError();

	vlUInt uiFrameCount = VTFFile->GetFrameCount();
	vlUInt uiFaceCount = VTFFile->GetFaceCount();
	vlUInt uiMipmapCount = VTFFile->GetMipmapCount();
	vlUInt uiChunkCount = uiMipmapCount * uiFrameCount * uiFaceCount;

	if(uiInfoSize < sizeof(SVTFAuxCompressionInfoHeader) + uiChunkCount * sizeof(vlUInt))
	{
		Error.Set("File may be corrupt; auxiliary compression resource is too small.");
		return vlFalse;
	}

	const vlUInt *lpSizes = (const vlUInt *)(lpInfo + sizeof(SVTFAuxCompressionInfoHeader));

	vlUInt uiSourceOffset = 0, uiDestOffset = 0, uiChunk = 0;

	for(vlInt i = (vlInt)uiMipmapCount - 1; i >= 0; i--)
	{
		vlUInt uiChunkSize = CVTFFile::ComputeMipmapSize(VTFFile->GetWidth(), VTFFile->GetHeight(), VTFFile->GetDepth(), (vlUInt)i, VTFFile->GetFormat());

		for(vlUInt j = 0; j < uiFrameCount; j++)
		{
			for(vlUInt k = 0; k < uiFaceCount; k++, uiChunk++)
			{
				vlUInt uiCompressedSize = lpSizes[uiChunk];

				if(uiSourceOffset + uiCompressedSize > uiSourceSize || uiDestOffset + uiChunkSize > uiDestSize)
				{
					Error.Set("File may be corrupt; auxiliary compressed image data is truncated.");
					return vlFalse;
				}

				switch(sMethod)
				{
				case AUX_COMPRESSION_METHOD_ZSTD:
					{
						size_t uiResult = ZSTD_decompress(lpDest + uiDestOffset, uiChunkSize, lpSource + uiSourceOffset, uiCompressedSize);
						if(ZSTD_isError(uiResult) || uiResult != uiChunkSize)
						{
							Error.Set("Error decompressing Zstandard compressed image data.");
							return vlFalse;
						}
					}
					break;
				case AUX_COMPRESSION_METHOD_DEFLATE:
					{
						mz_ulong uiResult = uiChunkSize;
						if(mz_uncompress(lpDest + uiDestOffset, &uiResult, lpSource + uiSourceOffset, uiCompressedSize) != MZ_OK || uiResult != uiChunkSize)
						{
							Error.Set("Error decompressing deflate compressed image data.");
							return vlFalse;
						}
					}
					break;
				default:
					Error.SetFormatted("Unsupported auxiliary compression method %d.", sMethod);
					return vlFalse;
				}

				uiSourceOffset += uiCompressedSize;
				uiDestOffset += uiChunkSize;
			}
		}
	}

	return vlTrue;
}

vlBool CVTFFile::IsPowerOfTwo(vlUInt uiSize)
{
	return uiSize > 0 && (uiSize & (uiSize - 1)) == 0;
}

vlUInt CVTFFile::NextPowerOfTwo(vlUInt uiSize)
{
	if(uiSize == 0)
	{
		return 1;
	}

	if(this->IsPowerOfTwo(uiSize))
	{
		return uiSize;
	}

	uiSize--;
	for(vlUInt i = 1; i <= sizeof(vlUInt) * 4; i <<= 1)
	{
		uiSize = uiSize | (uiSize >> i);
	}
	uiSize++;

	return uiSize;
}

vlUInt CVTFFile::ComputeResizedDimension(vlUInt uiSize, VTFResizeMethod ResizeMethod)
{
	vlUInt uiBiggest, uiSmallest;

	switch(ResizeMethod)
	{
	case RESIZE_NEAREST_POWER2:
	case RESIZE_BIGGEST_POWER2:
	case RESIZE_SMALLEST_POWER2:
		if(this->IsPowerOfTwo(uiSize))
		{
			return uiSize;
		}

		uiBiggest = this->NextPowerOfTwo(uiSize);
		uiSmallest = uiBiggest >> 1;
		break;
	case RESIZE_NEAREST_MULTIPLE4:
	case RESIZE_BIGGEST_MULTIPLE4:
	case RESIZE_SMALLEST_MULTIPLE4:
		if(uiSize % 4 == 0)
		{
			return uiSize;
		}

		uiBiggest = (uiSize + 3) & ~3u;
		uiSmallest = uiBiggest - 4;
		break;
	default:
		return uiSize;
	}

	if(uiSmallest == 0)
	{
		return uiBiggest;
	}

	switch(ResizeMethod)
	{
	case RESIZE_SMALLEST_POWER2:
	case RESIZE_SMALLEST_MULTIPLE4:
		return uiSmallest;
	case RESIZE_NEAREST_POWER2:
	case RESIZE_NEAREST_MULTIPLE4:
		return uiSize - uiSmallest < uiBiggest - uiSize ? uiSmallest : uiBiggest;
	default:
		return uiBiggest;
	}
}

//
// IsLoaded()
// Returns true if a image has been created or loaded.  Use GetHasImage()
// and GetHasThumbnail() to determine if any image data is associated with
// the image or if it was a header only load operation.
//
vlBool CVTFFile::IsLoaded() const
{
	return this->Header != 0;
}

vlBool CVTFFile::Load(const vlChar *cFileName, vlBool bHeaderOnly)
{
	IO::Readers::CFileReader Stream(this->Error, cFileName);

	return this->Load(&Stream, bHeaderOnly);
}

vlBool CVTFFile::Load(const vlVoid *lpData, vlUInt uiBufferSize, vlBool bHeaderOnly)
{
	IO::Readers::CMemoryReader Stream(this->Error, lpData, uiBufferSize);

	return this->Load(&Stream, bHeaderOnly);
}

vlBool CVTFFile::Load(vlVoid *pUserData, vlBool bHeaderOnly)
{
	IO::Readers::CProcReader Stream(this->Error, this->Procs, pUserData);

	return this->Load(&Stream, bHeaderOnly);
}

vlBool CVTFFile::Save(const vlChar *cFileName) const
{
	IO::Writers::CFileWriter Stream(this->Error, cFileName);

	return this->Save(&Stream);
}

vlBool CVTFFile::Save(vlVoid *lpData, vlUInt uiBufferSize, vlUInt &uiSize) const
{
	uiSize = 0;

	IO::Writers::CMemoryWriter MemoryWriter(this->Error, lpData, uiBufferSize);

	vlBool bResult = this->Save(&MemoryWriter);

	uiSize = MemoryWriter.GetStreamSize();

	return bResult;
}

vlBool CVTFFile::Save(vlVoid *pUserData) const
{
	IO::Writers::CProcWriter Stream(this->Error, this->Procs, pUserData);

	return this->Save(&Stream);
}

//
// IsHeaderValid()
//
vlBool CVTFFile::IsHeaderValid(const SVTFHeader &Header, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;
	if(Header.ResourceCount > VTF_RSRC_MAX_DICTIONARY_ENTRIES)
	{
		Error.SetFormatted("File may be corrupt; directory length %u exceeds maximum dictionary length of %u.",
			Header.ResourceCount, (vlUInt)VTF_RSRC_MAX_DICTIONARY_ENTRIES);
		return vlFalse;
	}

	vlInt iImageFormat, iLowResImageFormat;
	memcpy(&iImageFormat, &Header.ImageFormat, sizeof(vlInt));
	memcpy(&iLowResImageFormat, &Header.LowResImageFormat, sizeof(vlInt));

	if(iImageFormat != (vlInt)IMAGE_FORMAT_NONE &&
	   (iImageFormat < 0 || iImageFormat >= (vlInt)IMAGE_FORMAT_COUNT))
	{
		Error.SetFormatted("File may be corrupt; image format %d is not a known format.",
			iImageFormat);
		return vlFalse;
	}

	if(iLowResImageFormat != (vlInt)IMAGE_FORMAT_NONE &&
	   (iLowResImageFormat < 0 || iLowResImageFormat >= (vlInt)IMAGE_FORMAT_COUNT))
	{
		Error.SetFormatted("File may be corrupt; low resolution image format %d is not a known format.",
			iLowResImageFormat);
		return vlFalse;
	}

	if(iImageFormat != (vlInt)IMAGE_FORMAT_NONE)
	{
		if(Header.Width == 0 || Header.Height == 0 || Header.Depth == 0)
		{
			Error.SetFormatted("File may be corrupt; image dimensions %u x %u x %u contain a zero.",
				(vlUInt)Header.Width, (vlUInt)Header.Height, (vlUInt)Header.Depth);
			return vlFalse;
		}

		if(Header.MipCount == 0)
		{
			Error.Set("File may be corrupt; image has no mip levels.");
			return vlFalse;
		}
	}

	if(Header.Frames == 0)
	{
		Error.Set("File may be corrupt; image has no frames.");
		return vlFalse;
	}

	if(iImageFormat != (vlInt)IMAGE_FORMAT_NONE)
	{
		vlUInt uiFaces = Header.Flags & TEXTUREFLAGS_ENVMAP ? CUBEMAP_FACE_COUNT : 1;
		vlUInt64 uiTotal = 0;

		vlUInt uiWidth = Header.Width, uiHeight = Header.Height, uiDepth = Header.Depth;
		for(vlUInt i = 0; i < Header.MipCount; i++)
		{
			uiTotal += (vlUInt64)CVTFFile::ComputeImageSize(uiWidth, uiHeight, uiDepth, Header.ImageFormat);

			uiWidth = uiWidth > 1 ? uiWidth >> 1 : 1;
			uiHeight = uiHeight > 1 ? uiHeight >> 1 : 1;
			uiDepth = uiDepth > 1 ? uiDepth >> 1 : 1;
		}

		uiTotal *= (vlUInt64)uiFaces * (vlUInt64)Header.Frames;

		if(uiTotal > (vlUInt64)0xffffffffu)
		{
			Error.Set("File may be corrupt; image data size overflows.");
			return vlFalse;
		}

		if(uiTotal == 0)
		{
			Error.SetFormatted("File may be corrupt; image format %d has no image data.", iImageFormat);
			return vlFalse;
		}
	}

	return vlTrue;
}

// -----------------------------------------------------------------------------------
// vlBool Load(IO::Readers::IReader *Reader, vlBool bHeaderOnly)
//
// Loads a VTF file from a stream into memory.
// Reader - The stream to read from.
// bHeaderOnly - only read in the header if true (dont allocate and read image data in)
// ------------------------------------------------------------------------------------
vlBool CVTFFile::Load(IO::Readers::IReader *Reader, vlBool bHeaderOnly)
{
	this->Destroy();

	try
	{
		if(!Reader->Open())
			throw 0;

		// Get the size of the .vtf file.
		vlUInt uiFileSize = Reader->GetStreamSize();

		// Check we at least have enough bytes for a header.
		if(uiFileSize < sizeof(SVTFFileHeader))
		{
			this->Error.Set("File is corrupt; file to small for it's header.");
			throw 0;
		}

		SVTFFileHeader FileHeader;

		// read the file header
		memset(&FileHeader, 0, sizeof(SVTFFileHeader));
		if(Reader->Read(&FileHeader, sizeof(SVTFFileHeader)) != sizeof(SVTFFileHeader))
		{
			throw 0;
		}

		if(memcmp(FileHeader.TypeString, "VTF\0", 4) != 0)
		{
			this->Error.Set("File signature does not match 'VTF'.");
			throw 0;
		}

		if(FileHeader.Version[0] != VTF_MAJOR_VERSION || (FileHeader.Version[1] < 0 || FileHeader.Version[1] > VTF_MINOR_VERSION))
		{
			this->Error.SetFormatted("File version %u.%u does not match %d.%d to %d.%d.", FileHeader.Version[0], FileHeader.Version[1], VTF_MAJOR_VERSION, 0, VTF_MAJOR_VERSION, VTF_MINOR_VERSION);
			throw 0;
		}

		if(FileHeader.HeaderSize < sizeof(SVTFFileHeader))
		{
			this->Error.SetFormatted("File header size %u B is smaller than the %u B minimum expected.", FileHeader.HeaderSize, (vlUInt)sizeof(SVTFFileHeader));
			throw 0;
		}

		vlUInt uiMaxHeaderSize = (vlUInt)(sizeof(SVTFHeader_76_A) + VTF_RSRC_MAX_DICTIONARY_ENTRIES * sizeof(SVTFResource));
		if(FileHeader.HeaderSize > uiMaxHeaderSize)
		{
			this->Error.SetFormatted("File header size %u B is larger than the %u B maximum expected.", FileHeader.HeaderSize, uiMaxHeaderSize);
			throw 0;
		}

		Reader->Seek(0, FILE_BEGIN);

		this->Header = new SVTFHeader;
		memset(this->Header, 0, sizeof(SVTFHeader));

		// read the header
		if(Reader->Read(this->Header, FileHeader.HeaderSize) != FileHeader.HeaderSize)
		{
			throw 0;
		}

		memset(this->Header->Data, 0, sizeof(this->Header->Data));

		if(this->Header->Version[0] < VTF_MAJOR_VERSION || (this->Header->Version[0] == VTF_MAJOR_VERSION && this->Header->Version[1] < VTF_MINOR_VERSION_MIN_VOLUME))
		{
			// set depth if version is lower than 7.2
			this->Header->Depth = 1;
		}

		if(!this->GetSupportsResources())
		{
			// set resource count if version is lower than 7.3
			this->Header->ResourceCount = 0;
		}

		if(this->Header->LowResImageWidth == 0 || this->Header->LowResImageHeight == 0)
		{
			this->Header->LowResImageFormat = IMAGE_FORMAT_NONE;
			this->Header->LowResImageWidth = 0;
			this->Header->LowResImageHeight = 0;
		}

		// Everything past this point sizes buffers and computes offsets.. sanity check it!!
		if(!CVTFFile::IsHeaderValid(*this->Header, &this->Error))
		{
			throw 0;
		}

		// if we just want the header loaded, bail here
		if(bHeaderOnly)
		{
			Reader->Close();
			return vlTrue;
		}

		// work out how big out buffers need to be
		this->uiImageBufferSize = this->ComputeImageSize(this->Header->Width, this->Header->Height, this->Header->Depth, this->Header->MipCount, this->Header->ImageFormat) * this->GetFaceCount() * this->GetFrameCount();

		if(this->Header->LowResImageFormat != IMAGE_FORMAT_NONE)
		{
			this->uiThumbnailBufferSize = this->ComputeImageSize(this->Header->LowResImageWidth, this->Header->LowResImageHeight, 1, this->Header->LowResImageFormat);
		}
		else
		{
			this->uiThumbnailBufferSize = 0;
		}

		// read the resource directory if version > 7.3
		vlUInt uiThumbnailBufferOffset = 0, uiImageDataOffset = 0;
		if(this->Header->ResourceCount)
		{
			if(this->Header->ResourceCount > VTF_RSRC_MAX_DICTIONARY_ENTRIES)
			{
				this->Error.SetFormatted("File may be corrupt; directory length %u exceeds maximum dictionary length of %u.", this->Header->ResourceCount, VTF_RSRC_MAX_DICTIONARY_ENTRIES);
				throw 0;
			}

			for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
			{
				switch(this->Header->Resources[i].Type)
				{
				case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
					if(this->Header->LowResImageFormat == IMAGE_FORMAT_NONE)
					{
						this->Error.Set("File may be corrupt; unexpected low resolution image directory entry.");
						throw 0;
					}
					if(uiThumbnailBufferOffset != 0)
					{
						this->Error.Set("File may be corrupt; multiple low resolution image directory entries.");
						throw 0;
					}
					uiThumbnailBufferOffset = this->Header->Resources[i].Data;
					break;
				case VTF_LEGACY_RSRC_IMAGE:
					if(uiImageDataOffset != 0)
					{
						this->Error.Set("File may be corrupt; multiple image directory entries.");
						throw 0;
					}
					uiImageDataOffset = this->Header->Resources[i].Data;
					break;
				default:
					if((this->Header->Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK) == 0)
					{
						if(this->Header->Resources[i].Data + sizeof(vlUInt) > uiFileSize)
						{
							this->Error.Set("File may be corrupt; file to small for it's resource data.");
							throw 0;
						}

						vlUInt uiSize = 0;
						Reader->Seek(this->Header->Resources[i].Data, FILE_BEGIN);
						if(Reader->Read(&uiSize, sizeof(vlUInt)) != sizeof(vlUInt))
						{
							throw 0;
						}

						if(this->Header->Resources[i].Data + sizeof(vlUInt) + uiSize > uiFileSize)
						{
							this->Error.Set("File may be corrupt; file to small for it's resource data.");
							throw 0;
						}

						this->Header->Data[i].Size = uiSize;
						this->Header->Data[i].Data = new vlByte[uiSize];
						if(Reader->Read(this->Header->Data[i].Data, uiSize) != uiSize)
						{
							throw 0;
						}
					}
					break;
				}
			}
		}
		else
		{
			uiThumbnailBufferOffset = this->Header->HeaderSize;
			uiImageDataOffset = uiThumbnailBufferOffset + this->uiThumbnailBufferSize;
		}

		vlUInt uiAuxIndex = VTF_RSRC_MAX_DICTIONARY_ENTRIES;
		vlUInt uiAuxImageBufferSize = 0;

		if(this->GetSupportsAuxCompression())
		{
			for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
			{
				if(this->Header->Resources[i].Type == VTF_RSRC_AUX_COMPRESSION_INFO)
				{
					uiAuxIndex = i;
					break;
				}
			}
		}

		if(uiAuxIndex != VTF_RSRC_MAX_DICTIONARY_ENTRIES)
		{
			if(this->Header->Data[uiAuxIndex].Size < sizeof(SVTFAuxCompressionInfoHeader))
			{
				this->Error.Set("File may be corrupt; auxiliary compression resource is too small.");
				throw 0;
			}

			const SVTFAuxCompressionInfoHeader *Info = (const SVTFAuxCompressionInfoHeader *)this->Header->Data[uiAuxIndex].Data;

			this->sAuxCompressionLevel = Info->Level;
			this->sAuxCompressionMethod = Info->Method <= 0 ? AUX_COMPRESSION_METHOD_DEFLATE : Info->Method;

			if(this->sAuxCompressionLevel == VTF_AUX_COMPRESSION_LEVEL_NONE)
			{
				uiAuxIndex = VTF_RSRC_MAX_DICTIONARY_ENTRIES;
			}
			else if(this->sAuxCompressionMethod != AUX_COMPRESSION_METHOD_DEFLATE && this->sAuxCompressionMethod != AUX_COMPRESSION_METHOD_ZSTD)
			{
				this->Error.SetFormatted("File may be corrupt; unsupported auxiliary compression method %d.", this->sAuxCompressionMethod);
				throw 0;
			}
			else
			{
				vlUInt uiChunkCount = this->GetMipmapCount() * this->GetFrameCount() * this->GetFaceCount();

				if(this->Header->Data[uiAuxIndex].Size < sizeof(SVTFAuxCompressionInfoHeader) + uiChunkCount * sizeof(vlUInt))
				{
					this->Error.Set("File may be corrupt; auxiliary compression resource is too small.");
					throw 0;
				}

				const vlUInt *lpSizes = (const vlUInt *)(this->Header->Data[uiAuxIndex].Data + sizeof(SVTFAuxCompressionInfoHeader));
				for(vlUInt i = 0; i < uiChunkCount; i++)
				{
					uiAuxImageBufferSize += lpSizes[i];
				}
			}
		}

		// sanity check
		// headersize + lowbuffersize + buffersize *should* equal the filesize
		vlUInt uiImageDataSize = uiAuxIndex != VTF_RSRC_MAX_DICTIONARY_ENTRIES ? uiAuxImageBufferSize : this->uiImageBufferSize;
		if(this->Header->HeaderSize > uiFileSize || uiThumbnailBufferOffset + this->uiThumbnailBufferSize > uiFileSize || uiImageDataOffset + uiImageDataSize > uiFileSize)
		{
			this->Error.Set("File may be corrupt; file to small for it's image data.");
			throw 0;
		}

		if(uiThumbnailBufferOffset == 0)
		{
			this->Header->LowResImageFormat = IMAGE_FORMAT_NONE;
		}

		// assuming all is well, size our data buffers
		if(this->Header->LowResImageFormat != IMAGE_FORMAT_NONE)
		{
			this->lpThumbnailImageData = new vlByte[this->uiThumbnailBufferSize];

			// load the low res data
			Reader->Seek(uiThumbnailBufferOffset, FILE_BEGIN);
			if(Reader->Read(this->lpThumbnailImageData, this->uiThumbnailBufferSize) != this->uiThumbnailBufferSize)
			{
				throw 0;
			}
		}

		if(uiImageDataOffset == 0)
		{
			this->Header->ImageFormat = IMAGE_FORMAT_NONE;
		}

		if(this->Header->ImageFormat != IMAGE_FORMAT_NONE)
		{
			this->lpImageData = new vlByte[this->uiImageBufferSize];

			// load the high-res data
			Reader->Seek(uiImageDataOffset, FILE_BEGIN);

			if(uiAuxIndex != VTF_RSRC_MAX_DICTIONARY_ENTRIES)
			{
				// image data is kept uncompressed in memory
				vlByte *lpCompressedData = new vlByte[uiAuxImageBufferSize];

				if(Reader->Read(lpCompressedData, uiAuxImageBufferSize) != uiAuxImageBufferSize)
				{
					delete []lpCompressedData;
					throw 0;
				}

				vlBool bResult = DecompressAuxData(this, lpCompressedData, uiAuxImageBufferSize, this->lpImageData, this->uiImageBufferSize, this->Header->Data[uiAuxIndex].Data, this->Header->Data[uiAuxIndex].Size, this->sAuxCompressionMethod);

				delete []lpCompressedData;

				if(!bResult)
				{
					throw 0;
				}
			}
			else if(Reader->Read(this->lpImageData, this->uiImageBufferSize) != this->uiImageBufferSize)
			{
				throw 0;
			}
		}

		// rebuilt on save
		if(this->GetHasResource(VTF_RSRC_AUX_COMPRESSION_INFO))
		{
			this->SetResourceData(VTF_RSRC_AUX_COMPRESSION_INFO, 0, 0);
		}

		// Fixup order to be sorted
		CVTFFile::SortResources(*this->Header);

		// Fixup resource offsets for writing.
		this->ComputeResources();
	}
	catch(...)
	{
		Reader->Close();

		this->Destroy();

		return vlFalse;
	}

	Reader->Close();

	return vlTrue;
}

//
// Save()
// Saves the curret image.  Basic format checking is done.
//
vlBool CVTFFile::Save(IO::Writers::IWriter *Writer) const
{
	if(!this->IsLoaded() || !this->GetHasImage())
	{
		this->Error.Set("No image to save.");
		return vlFalse;
	}

	// ToDo: Check if the image buffer is ok.
	//       Check flags and other header values.

	// recompress the image data
	vlBool bAuxCompressed = const_cast<CVTFFile*>(this)->ComputeAuxCompression(vlTrue);

	try
	{
		if(!Writer->Open())
			throw 0;

		if(this->GetSupportsResources())
		{
			// the dictionary and the offsets it holds change when the image data is compressed
			SVTFHeader SaveHeader = *this->Header;
			vlUInt uiImageBufferSize = this->uiImageBufferSize;

			if(bAuxCompressed)
			{
				if(SaveHeader.ResourceCount == VTF_RSRC_MAX_DICTIONARY_ENTRIES)
				{
					this->Error.SetFormatted("Maximum directory entry count %u reached; cannot add the auxiliary compression resource.", VTF_RSRC_MAX_DICTIONARY_ENTRIES);
					throw 0;
				}

				vlUInt uiAuxIndex = CVTFFile::InsertResource(SaveHeader, VTF_RSRC_AUX_COMPRESSION_INFO);
				SaveHeader.Data[uiAuxIndex].Size = this->uiAuxCompressionInfoSize;
				SaveHeader.Data[uiAuxIndex].Data = this->lpAuxCompressionInfo;

				SaveHeader.HeaderSize = sizeof(SVTFHeader_76_A) + SaveHeader.ResourceCount * sizeof(SVTFResource);
				uiImageBufferSize = this->uiAuxCompressedBufferSize;
			}

			// fix up the resource offsets for the sizes we are about to write
			vlUInt uiOffset = SaveHeader.HeaderSize;
			for(vlUInt i = 0; i < SaveHeader.ResourceCount; i++)
			{
				switch(SaveHeader.Resources[i].Type)
				{
				case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
					SaveHeader.Resources[i].Data = uiOffset;
					uiOffset += this->uiThumbnailBufferSize;
					break;
				case VTF_LEGACY_RSRC_IMAGE:
					SaveHeader.Resources[i].Data = uiOffset;
					uiOffset += uiImageBufferSize;
					break;
				default:
					if((SaveHeader.Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK) == 0)
					{
						SaveHeader.Resources[i].Data = uiOffset;
						uiOffset += sizeof(vlUInt) + SaveHeader.Data[i].Size;
					}
					break;
				}
			}

			// Write the header
			if(Writer->Write(&SaveHeader, SaveHeader.HeaderSize) != SaveHeader.HeaderSize)
			{
				throw 0;
			}

			for(vlUInt i = 0; i < SaveHeader.ResourceCount; i++)
			{
				switch(SaveHeader.Resources[i].Type)
				{
				case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
					if(this->lpThumbnailImageData != 0 && this->uiThumbnailBufferSize != 0)
					{
						if(Writer->Write(this->lpThumbnailImageData, this->uiThumbnailBufferSize) != this->uiThumbnailBufferSize)
						{
							throw 0;
						}
					}
					break;
				case VTF_LEGACY_RSRC_IMAGE:
					{
						vlByte *lpData = bAuxCompressed ? this->lpAuxCompressedData : this->lpImageData;
						if(lpData != 0 && uiImageBufferSize != 0)
						{
							if(Writer->Write(lpData, uiImageBufferSize) != uiImageBufferSize)
							{
								throw 0;
							}
						}
					}
					break;
				default:
					if((SaveHeader.Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK) == 0)
					{
						if(Writer->Write(&SaveHeader.Data[i].Size, sizeof(vlUInt)) != sizeof(vlUInt))
						{
							throw 0;
						}

						if(SaveHeader.Data[i].Data != 0 && SaveHeader.Data[i].Size != 0 &&
						   Writer->Write(SaveHeader.Data[i].Data, SaveHeader.Data[i].Size) != SaveHeader.Data[i].Size)
						{
							throw 0;
						}
					}
				}
			}
		}
		else
		{
			// Write the header.
			if(Writer->Write(this->Header, this->Header->HeaderSize) != this->Header->HeaderSize)
			{
				throw 0;
			}

			if(this->Header->LowResImageFormat != IMAGE_FORMAT_NONE)
			{
				// write the thumbnail image data
				if(Writer->Write(this->lpThumbnailImageData, this->uiThumbnailBufferSize) != this->uiThumbnailBufferSize)
				{
					throw 0;
				}
			}

			if(this->Header->ImageFormat != IMAGE_FORMAT_NONE)
			{
				// write the image data
				if(Writer->Write(this->lpImageData, this->uiImageBufferSize) != this->uiImageBufferSize)
				{
					throw 0;
				}
			}
		}
	}
	catch(...)
	{
		Writer->Close();

		return vlFalse;
	}

	Writer->Close();

	return vlTrue;
}

//
// GetHasImage()
// A image can be loaded as header only, this function indicates weather
// image data was loaded or not.
//
vlBool CVTFFile::GetHasImage() const
{
	if(!this->IsLoaded())
		return vlFalse;

	return this->lpImageData != 0;
}

//
// GetMajorVersion()
// Returns the size of the VTF file major version number.
//
vlUInt CVTFFile::GetMajorVersion() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Version[0];
}

//
// GetMinorVersion()
// Returns the size of the VTF file minor version number.
//
vlUInt CVTFFile::GetMinorVersion() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Version[1];
}

//
// SetVersion()
// Retargets the loaded image at another version of the VTF format.
//
vlBool CVTFFile::SetVersion(vlUInt uiMajor, vlUInt uiMinor)
{
	if(!this->IsLoaded())
	{
		this->Error.Set("No image loaded.");
		return vlFalse;
	}

	if(uiMajor != VTF_MAJOR_VERSION || uiMinor > VTF_MINOR_VERSION)
	{
		this->Error.SetFormatted("File version %u.%u does not match %d.%d to %d.%d.", uiMajor, uiMinor, VTF_MAJOR_VERSION, 0, VTF_MAJOR_VERSION, VTF_MINOR_VERSION);
		return vlFalse;
	}

	if(this->Header->Version[0] == uiMajor && this->Header->Version[1] == uiMinor)
	{
		return vlTrue;
	}

	if(uiMinor < VTF_MINOR_VERSION_MIN_VOLUME && this->GetDepth() > 1)
	{
		this->Error.SetFormatted("Volume textures are only supported in version %d.%d and up.", VTF_MAJOR_VERSION, VTF_MINOR_VERSION_MIN_VOLUME);
		return vlFalse;
	}

	// ToDo: throw away the sphere map
	vlBool bHasSphereMap = (this->Header->Flags & TEXTUREFLAGS_ENVMAP) != 0
		&& this->Header->Version[1] < VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP
		&& this->Header->StartFrame != 0xffff;

	if(bHasSphereMap && uiMinor >= VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP)
	{
		this->Error.SetFormatted("Cubemaps with 7th spheremap face are not supported in version %d.%d and up", VTF_MAJOR_VERSION, VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP);
		return vlFalse;
	}

	this->Header->Version[0] = uiMajor;
	this->Header->Version[1] = uiMinor;

	if(this->Header->Flags & TEXTUREFLAGS_ENVMAP)
	{
		if(uiMinor < VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP)
		{
			if(!bHasSphereMap)
			{
				this->Header->StartFrame = 0xffff;
			}
		}
		else if(this->Header->StartFrame == 0xffff)
		{
			this->Header->StartFrame = 0;
		}
	}

	if(!this->GetSupportsAuxCompression())
	{
		this->sAuxCompressionLevel = VTF_AUX_COMPRESSION_LEVEL_NONE;
		this->DestroyAuxCompression();
	}

	if(!this->GetSupportsResources())
	{
		for(vlUInt i = 0; i < VTF_RSRC_MAX_DICTIONARY_ENTRIES; i++)
		{
			delete []this->Header->Data[i].Data;
			this->Header->Data[i].Data = 0;
			this->Header->Data[i].Size = 0;
		}

		memset(this->Header->Resources, 0, sizeof(this->Header->Resources));
		this->Header->ResourceCount = 0;
	}
	else if(this->Header->ResourceCount == 0)
	{
		if(this->Header->LowResImageFormat != IMAGE_FORMAT_NONE)
		{
			this->Header->Resources[this->Header->ResourceCount++].Type = VTF_LEGACY_RSRC_LOW_RES_IMAGE;
		}

		this->Header->Resources[this->Header->ResourceCount++].Type = VTF_LEGACY_RSRC_IMAGE;
	}

	this->ComputeResources();

	return vlTrue;
}

//
// GetResourceSortKey()
// Returns the value the engine sorts and binary searches the resource dictionary on.
//
vlUInt CVTFFile::GetResourceSortKey(vlUInt uiType)
{
	return uiType & 0x00ffffff;
}

//
// SortResources()
// Sorts a resource dictionary by resource ID.
//
vlVoid CVTFFile::SortResources(SVTFHeader &Header)
{
	// insertion sort
	for(vlUInt i = 1; i < Header.ResourceCount; i++)
	{
		SVTFResource Resource = Header.Resources[i];
		SVTFResourceData Data = Header.Data[i];

		vlUInt uiKey = CVTFFile::GetResourceSortKey(Resource.Type);

		vlUInt j = i;
		while(j > 0 && CVTFFile::GetResourceSortKey(Header.Resources[j - 1].Type) > uiKey)
		{
			Header.Resources[j] = Header.Resources[j - 1];
			Header.Data[j] = Header.Data[j - 1];
			j--;
		}

		Header.Resources[j] = Resource;
		Header.Data[j] = Data;
	}
}

//
// InsertResource()
// Inserts a resource of the given type into a dictionary in sorted order
//
vlUInt CVTFFile::InsertResource(SVTFHeader &Header, vlUInt uiType)
{
	vlUInt uiKey = CVTFFile::GetResourceSortKey(uiType);

	vlUInt uiIndex = 0;
	while(uiIndex < Header.ResourceCount && CVTFFile::GetResourceSortKey(Header.Resources[uiIndex].Type) < uiKey)
	{
		uiIndex++;
	}

	for(vlUInt i = Header.ResourceCount; i > uiIndex; i--)
	{
		Header.Resources[i] = Header.Resources[i - 1];
		Header.Data[i] = Header.Data[i - 1];
	}

	Header.Resources[uiIndex].Type = uiType;
	Header.Resources[uiIndex].Data = 0;

	Header.Data[uiIndex].Size = 0;
	Header.Data[uiIndex].Data = 0;

	Header.ResourceCount++;

	return uiIndex;
}

//
// ComputeResources()
// Computes header VTF directory resources.
//
vlVoid CVTFFile::ComputeResources()
{
	if(!this->IsLoaded())
		return;

	// Correct resource count.
	if(!this->GetSupportsResources())
	{
		this->Header->ResourceCount = 0;
	}

	// Correct header size.
	STATIC_ASSERT(VTF_MAJOR_VERSION == 7, "HeaderSize needs calculation for new major version.");
	STATIC_ASSERT(VTF_MINOR_VERSION == 6, "HeaderSize needs calculation for new minor version.");
	switch(this->Header->Version[0])
	{
	case 7:
		switch(this->Header->Version[1])
		{
		case 0:
			this->Header->HeaderSize = sizeof(SVTFHeader_70_A);
			break;
		case 1:
			this->Header->HeaderSize = sizeof(SVTFHeader_71_A);
			break;
		case 2:
			this->Header->HeaderSize = sizeof(SVTFHeader_72_A);
			break;
		case 3:
			this->Header->HeaderSize = sizeof(SVTFHeader_73_A) + this->Header->ResourceCount * sizeof(SVTFResource);
			break;
		case 4:
			this->Header->HeaderSize = sizeof(SVTFHeader_74_A) + this->Header->ResourceCount * sizeof(SVTFResource);
			break;
		case 5:
			this->Header->HeaderSize = sizeof(SVTFHeader_75_A) + this->Header->ResourceCount * sizeof(SVTFResource);
			break;
		case 6:
			this->Header->HeaderSize = sizeof(SVTFHeader_76_A) + this->Header->ResourceCount * sizeof(SVTFResource);
			break;
		}
		break;
	}

	// Correct resource offsets.
	vlUInt uiOffset = this->Header->HeaderSize;
	for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
	{
		switch(this->Header->Resources[i].Type)
		{
		case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
			this->Header->Resources[i].Data = uiOffset;
			uiOffset += this->uiThumbnailBufferSize;
			break;
		case VTF_LEGACY_RSRC_IMAGE:
			this->Header->Resources[i].Data = uiOffset;
			uiOffset += this->uiImageBufferSize;
			break;
		default:
			if((this->Header->Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK) == 0)
			{
				this->Header->Resources[i].Data = uiOffset;
				uiOffset += sizeof(vlUInt) + this->Header->Data[i].Size;
			}
			break;
		}
	}
}

//
// GetSize()
// Returns the size of the VTF file in bytes.
//
vlUInt CVTFFile::GetSize() const
{
	if(!this->IsLoaded())
		return 0;

	vlUInt uiResourceSize = 0;
	if(this->GetSupportsResources())
	{
		for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
		{
			switch(this->Header->Resources[i].Type)
			{
			case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
			case VTF_LEGACY_RSRC_IMAGE:
				break;
			default:
				if((this->Header->Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK) == 0)
				{
					uiResourceSize += sizeof(vlUInt) + this->Header->Data[i].Size;
				}
				break;
			}
		}
	}

	vlUInt uiImageSize = this->uiImageBufferSize;
	vlUInt uiHeaderSize = this->Header->HeaderSize;
	if(const_cast<CVTFFile*>(this)->ComputeAuxCompression(vlFalse))
	{
		uiImageSize = this->uiAuxCompressedBufferSize;
		uiHeaderSize += sizeof(SVTFResource);
		uiResourceSize += sizeof(vlUInt) + this->uiAuxCompressionInfoSize;
	}

	return uiHeaderSize + this->uiThumbnailBufferSize + uiImageSize + uiResourceSize;
}

//
// GetWidth()
// Gets the width of the largest level mipmap.
//
vlUInt CVTFFile::GetWidth() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Width;
}

//
// GetHeight()
// Gets the height of the largest level mipmap.
//
vlUInt CVTFFile::GetHeight() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Height;
}

//
// GetDepth()
// Gets the depth of the largest level mipmap.
//
vlUInt CVTFFile::GetDepth() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Depth;
}

//
// GetFrameCount()
// Gets the number of frames the image has.  All images have at least 1 frame.
//
vlUInt CVTFFile::GetFrameCount() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Frames;
}

//---------------------------------------------------------------------------------
// GetFaceCount()
//
// Returns the number of faces in the texture based on the status of the header
// flags. Cubemaps have 6 or 7 faces, others just 1.
//---------------------------------------------------------------------------------
vlUInt CVTFFile::GetFaceCount() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Flags & TEXTUREFLAGS_ENVMAP ? (this->Header->StartFrame != 0xffff && this->Header->Version[1] < VTF_MINOR_VERSION_MIN_NO_SPHERE_MAP ? CUBEMAP_FACE_COUNT : CUBEMAP_FACE_COUNT - 1) : 1;
}

//
// GetMipmapCount()
// Gets the number of mipmaps the image has.
//
vlUInt CVTFFile::GetMipmapCount() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->MipCount;
}

//
// GetStartFrame()
// Gets the first frame in the animation sequence.  If the image is
// an enviroment map and 0xffff is returned, the enviroment map has
// no sphere map.
//
vlUInt CVTFFile::GetStartFrame() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->StartFrame;
}

//
// SetStartFrame()
// Sets the first frame in the animation sequence.
//
vlVoid CVTFFile::SetStartFrame(vlUInt uiStartFrame)
{
	if(!this->IsLoaded())
		return;

	// Note: Valve informs us that animated enviroment maps ARE possible.
	// The StartFrame MAY be valid but there is the issue of the enviroment
	// maps without sphere maps.  This is trivial...

	// Don't let the user set the start frame of an enviroment map.
	if(this->Header->Flags & TEXTUREFLAGS_ENVMAP)
	{
		return;
	}

	if(uiStartFrame >= (vlUInt)this->Header->Frames)
	{
		uiStartFrame = (vlUInt)this->Header->Frames - 1;
	}

	this->Header->StartFrame = (vlUShort)uiStartFrame;
}

//
// GetFlags()
// Gets the flags associated with the image.  These flags
// are stored in the VTFImageFlag enumeration.
//
vlUInt CVTFFile::GetFlags() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->Flags;
}

// SetFlags()
// Sets the flags associated with the image.  These flags
// are stored in the VTFImageFlag enumeration.
//
vlVoid CVTFFile::SetFlags(vlUInt uiFlags)
{
	if(!this->IsLoaded())
		return;

	// Don't let the user set flags critical to the image's format.
	//if(this->Header->Version[0] < VTF_MAJOR_VERSION || (this->Header->Version[0] == VTF_MAJOR_VERSION && this->Header->Version[1] <= VTF_MINOR_VERSION_MIN_RESOURCE))
	//{
	//	if(this->Header->Flags & TEXTUREFLAGS_DEPRECATED_NOCOMPRESS)
	//		uiFlags |= TEXTUREFLAGS_DEPRECATED_NOCOMPRESS;
	//	else
	//		uiFlags &= ~TEXTUREFLAGS_DEPRECATED_NOCOMPRESS;
	//}

	if(this->Header->Flags & TEXTUREFLAGS_EIGHTBITALPHA)
		uiFlags |= TEXTUREFLAGS_EIGHTBITALPHA;
	else
		uiFlags &= ~TEXTUREFLAGS_EIGHTBITALPHA;

	if(this->Header->Flags & TEXTUREFLAGS_ENVMAP)
		uiFlags |= TEXTUREFLAGS_ENVMAP;
	else
		uiFlags &= ~TEXTUREFLAGS_ENVMAP;

	if(this->Header->Flags & TEXTUREFLAGS_ENVMAP)
		uiFlags |= TEXTUREFLAGS_ENVMAP;
	else
		uiFlags &= ~TEXTUREFLAGS_ENVMAP;

	this->Header->Flags = uiFlags;
}

//
// GetFlag()
// Gets the status of the specified flag in the image.
//
vlBool CVTFFile::GetFlag(VTFImageFlag ImageFlag) const
{
	if(!this->IsLoaded())
		return vlFalse;

	return (this->Header->Flags & ImageFlag) != 0;
}

//
// SetFlag()
// Sets the flag ImageFlag to bState (set or not set).  Flags critical
// to the image's format cannot be set.
//
vlVoid CVTFFile::SetFlag(VTFImageFlag ImageFlag, vlBool bState)
{
	if(!this->IsLoaded())
		return;

	//if(this->Header->Version[0] < VTF_MAJOR_VERSION || (this->Header->Version[0] == VTF_MAJOR_VERSION && this->Header->Version[1] <= VTF_MINOR_VERSION_MIN_RESOURCE))
	//{
	//	if(ImageFlag == TEXTUREFLAGS_DEPRECATED_NOCOMPRESS)
	//	{
	//		return;
	//	}
	//}

	// Don't let the user set flags critical to the image's format.
	if(ImageFlag == TEXTUREFLAGS_ONEBITALPHA || ImageFlag == TEXTUREFLAGS_EIGHTBITALPHA || ImageFlag == TEXTUREFLAGS_ENVMAP)
	{
		return;
	}

	if(bState)
	{
		this->Header->Flags |= ImageFlag;
	}
	else
	{
		this->Header->Flags &= ~ImageFlag;
	}
}

//
// GetBumpmapScale()
// Gets the bumpmap scale of the image.
//
vlSingle CVTFFile::GetBumpmapScale() const
{
	if(!this->IsLoaded())
		return 0.0f;

	return this->Header->BumpScale;
}

//
// SetBumpmapScale()
// Sets the bumpmap scale of the image.
//
vlVoid CVTFFile::SetBumpmapScale(vlSingle sBumpmapScale)
{
	if(!this->IsLoaded())
		return;

	this->Header->BumpScale = sBumpmapScale;
}

//
// GetReflectivity()
// Gets the reflectivity of the image.
//
vlVoid CVTFFile::GetReflectivity(vlSingle &sX, vlSingle &sY, vlSingle &sZ) const
{
	if(!this->IsLoaded())
		return;

	sX = this->Header->Reflectivity[0];
	sY = this->Header->Reflectivity[1];
	sZ = this->Header->Reflectivity[2];
}

//
// SetReflectivity()
// Sets the reflectivity of the image.
//
vlVoid CVTFFile::SetReflectivity(vlSingle sX, vlSingle sY, vlSingle sZ)
{
	if(!this->IsLoaded())
		return;

	this->Header->Reflectivity[0] = sX;
	this->Header->Reflectivity[1] = sY;
	this->Header->Reflectivity[2] = sZ;
}

//
// GetFormat()
// Gets the format of the image.
//
VTFImageFormat CVTFFile::GetFormat() const
{
	if(!this->IsLoaded())
		return IMAGE_FORMAT_NONE;

	return this->Header->ImageFormat;
}

//
// GetDecodeFormat()
// Gets the format the image data should be decoded as.
//
VTFImageFormat CVTFFile::GetDecodeFormat() const
{
	VTFImageFormat Format = this->GetFormat();

	if(Format == IMAGE_FORMAT_DXT1 && (this->Header->Flags & TEXTUREFLAGS_ONEBITALPHA))
		return IMAGE_FORMAT_DXT1_ONEBITALPHA;

	return Format;
}

//
// GetData()
// Gets the image data of the specified frame, face and mipmap in the format
// of the image.
//
vlByte *CVTFFile::GetData(vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipmapLevel) const
{
	if(!this->IsLoaded())
		return 0;

	if (this->lpImageData == 0 || this->uiImageBufferSize == 0 || this->Header->ImageFormat == IMAGE_FORMAT_NONE)
		return 0;

	return this->lpImageData + this->ComputeDataOffset(uiFrame, uiFace, uiSlice, uiMipmapLevel, this->Header->ImageFormat);
}

//
// SetData()
// Sets the image data of the specified frame, face and mipmap.  Image data
// must be in the format of the image.
//
vlVoid CVTFFile::SetData(vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipmapLevel, vlByte *lpData)
{
	if(!this->IsLoaded() || this->lpImageData == 0 || this->Header->ImageFormat == IMAGE_FORMAT_NONE)
		return;

	memcpy(this->lpImageData + this->ComputeDataOffset(uiFrame, uiFace, uiSlice, uiMipmapLevel, this->Header->ImageFormat), lpData, CVTFFile::ComputeMipmapSize(this->Header->Width, this->Header->Height, 1, uiMipmapLevel, this->Header->ImageFormat));

	this->DestroyAuxCompression();
}

//
// GetHasThumbnail()
// A image does not need a thumbnail, this function returns wheather
// the image has a thumbnail or not.
//
vlBool CVTFFile::GetHasThumbnail() const
{
	if(!this->IsLoaded())
		return vlFalse;

	return this->Header->LowResImageFormat != IMAGE_FORMAT_NONE;
}

//
// GetThumbnailWidth()
// Gets the width of the thumbnail image.
//
vlUInt CVTFFile::GetThumbnailWidth() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->LowResImageWidth;
}

//
// GetThumbnailHeight()
// Sets the height of the thumbnail image.
//
vlUInt CVTFFile::GetThumbnailHeight() const
{
	if(!this->IsLoaded())
		return 0;

	return this->Header->LowResImageHeight;
}

//
// GetThumbnailFormat()
// Gets the format of the thumbnail image.
//
VTFImageFormat CVTFFile::GetThumbnailFormat() const
{
	if(!this->IsLoaded())
		return IMAGE_FORMAT_NONE;

	return this->Header->LowResImageFormat;
}

//
// GetThumbnailData()
// Gets the thumbnail image data in the format of the image.  This "thumbnail"
// image is a small same of the original image used by the engine for color sampling
// when you hit the wall with a crowbar etc.
//
vlByte *CVTFFile::GetThumbnailData() const
{
	if(!this->IsLoaded())
		return 0;

	return this->lpThumbnailImageData;
}

//
// SetThumbnailData()
// Sets the thumbnail image data.  Image data must be in the format of the image.
//
vlVoid CVTFFile::SetThumbnailData(vlByte *lpData)
{
	if(!this->IsLoaded() || this->lpThumbnailImageData == 0)
		return;

	memcpy(this->lpThumbnailImageData, lpData, this->uiThumbnailBufferSize/*CVTFFile::ComputeImageSize(this->Header->LowResImageWidth, this->Header->LowResImageHeight, this->Header->LowResImageFormat)*/);
}

vlBool CVTFFile::GetSupportsResources() const
{
	if(!this->IsLoaded())
		return vlFalse;

	return this->Header->Version[0] > VTF_MAJOR_VERSION
		|| (this->Header->Version[0] == VTF_MAJOR_VERSION
			&& this->Header->Version[1] >= VTF_MINOR_VERSION_MIN_RESOURCE);
}

vlUInt CVTFFile::GetResourceCount() const
{
	if(!this->GetSupportsResources())
		return 0;

	return this->Header->ResourceCount;
}

vlUInt CVTFFile::GetResourceType(vlUInt uiIndex) const
{
	if(!this->GetSupportsResources())
		return 0;

	if(uiIndex >= this->Header->ResourceCount)
		return 0;

	return this->Header->Resources[uiIndex].Type;
}

vlBool CVTFFile::GetHasResource(vlUInt uiType) const
{
	if(!this->GetSupportsResources())
		return vlFalse;

	for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
	{
		if(this->Header->Resources[i].Type == uiType)
		{
			return vlTrue;
		}
	}

	return vlFalse;
}

vlVoid *CVTFFile::GetResourceData(vlUInt uiType, vlUInt &uiSize) const
{
	if(this->IsLoaded())
	{
		if(this->GetSupportsResources())
		{
			switch(uiType)
			{
			case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
				uiSize = this->uiThumbnailBufferSize;
				return this->lpThumbnailImageData;
				break;
			case VTF_LEGACY_RSRC_IMAGE:
				uiSize = this->uiImageBufferSize;
				return this->lpImageData;
				break;
			default:
				for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
				{
					if(this->Header->Resources[i].Type == uiType)
					{
						if(this->Header->Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK)
						{
							uiSize = sizeof(vlUInt);
							return &this->Header->Resources[i].Data;
						}
						else
						{
							uiSize = this->Header->Data[i].Size;
							return this->Header->Data[i].Data;
						}
					}
				}
				break;
			}
		}
		else
		{
			this->Error.Set("Resources require VTF file version v7.3 and up.");
		}
	}

	uiSize = 0;
	return 0;
}

vlVoid *CVTFFile::SetResourceData(vlUInt uiType, vlUInt uiSize, vlVoid *lpData)
{
	if(this->IsLoaded())
	{
		if(this->GetSupportsResources())
		{
			switch(uiType)
			{
			case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
				this->Error.Set("Low resolution image resource cannot be modified through resource interface.");
				break;
			case VTF_LEGACY_RSRC_IMAGE:
				this->Error.Set("Image resource cannot be modified through resource interface.");
				break;
			default:
				for(vlUInt i = 0; i < this->Header->ResourceCount; i++)
				{
					if(this->Header->Resources[i].Type == uiType)
					{
						if(uiSize == 0)
						{
							delete []this->Header->Data[i].Data;
							for(vlUInt j = i + 1; j < this->Header->ResourceCount; j++)
							{
								this->Header->Resources[j - 1] = this->Header->Resources[j];
								this->Header->Data[j - 1] = this->Header->Data[j];
							}
							this->Header->ResourceCount--;
							this->ComputeResources();
							return 0;
						}
						else
						{
							if(this->Header->Resources[i].Flags & RSRCF_HAS_NO_DATA_CHUNK)
							{
								if(uiSize != sizeof(vlUInt))
								{
									this->Error.Set("Resources with no data chunk must have size 4.");
									return 0;
								}
								if(lpData == 0)
								{
									this->Header->Resources[i].Data= 0;
								}
								else if(&this->Header->Resources[i].Data != lpData)
								{
									this->Header->Resources[i].Data = *(vlUInt *)lpData;
								}
								return &this->Header->Resources[i].Data;
							}
							else
							{
								if(this->Header->Data[i].Size != uiSize)
								{
									delete []this->Header->Data[i].Data;
									this->Header->Data[i].Size = uiSize;
									this->Header->Data[i].Data = new vlByte[uiSize];
									this->ComputeResources();
								}
								if(lpData == 0)
								{
									memset(this->Header->Data[i].Data, 0, this->Header->Data[i].Size);
								}
								else if(this->Header->Data[i].Data != lpData)
								{
									memcpy(this->Header->Data[i].Data, lpData, this->Header->Data[i].Size);
								}
								return this->Header->Data[i].Data;
							}
						}
					}
				}

				// Resource not found.
				if(uiSize != 0)
				{
					if(this->Header->ResourceCount == VTF_RSRC_MAX_DICTIONARY_ENTRIES)
					{
						this->Error.SetFormatted("Maximum directory entry count %u reached.", VTF_RSRC_MAX_DICTIONARY_ENTRIES);
						return 0;
					}

					vlBool bNoDataChunk = (uiType & (RSRCF_HAS_NO_DATA_CHUNK << 24)) != 0;
					if(bNoDataChunk && uiSize != sizeof(vlUInt))
					{
						this->Error.Set("Resources with no data chunk must have size 4.");
						return 0;
					}

					// The engine binary searches the dictionary, so keep it sorted.
					vlUInt uiIndex = CVTFFile::InsertResource(*this->Header, uiType);

					if(bNoDataChunk)
					{
						if(lpData != 0)
						{
							this->Header->Resources[uiIndex].Data = *(vlUInt *)lpData;
						}
						else
						{
							this->Header->Resources[uiIndex].Data = 0;
						}
						this->ComputeResources();
						return &this->Header->Resources[uiIndex].Data;
					}
					else
					{
						this->Header->Data[uiIndex].Size = uiSize;
						this->Header->Data[uiIndex].Data = new vlByte[uiSize];
						if(lpData != 0)
						{
							memcpy(this->Header->Data[uiIndex].Data, lpData, this->Header->Data[uiIndex].Size);
						}
						else
						{
							memset(this->Header->Data[uiIndex].Data, 0, this->Header->Data[uiIndex].Size);
						}
						this->ComputeResources();
						return this->Header->Data[uiIndex].Data;
					}
				}
				break;
			}
		}
		else
		{
			this->Error.Set("Resources require VTF file version v7.3 and up.");
		}
	}

	return 0;
}

vlBool CVTFFile::GetSupportsAuxCompression() const
{
	if(!this->IsLoaded())
		return vlFalse;

	return this->Header->Version[0] > VTF_MAJOR_VERSION
		|| (this->Header->Version[0] == VTF_MAJOR_VERSION
			&& this->Header->Version[1] >= VTF_MINOR_VERSION_MIN_AUX_COMPRESSION);
}

vlShort CVTFFile::GetAuxCompressionLevel() const
{
	if(!this->GetSupportsAuxCompression())
		return VTF_AUX_COMPRESSION_LEVEL_NONE;

	return this->sAuxCompressionLevel;
}

vlBool CVTFFile::SetAuxCompressionLevel(vlShort sLevel)
{
	if(!this->GetSupportsAuxCompression())
	{
		this->Error.SetFormatted("Auxiliary compression requires VTF file version v%d.%d and up.", VTF_MAJOR_VERSION, VTF_MINOR_VERSION_MIN_AUX_COMPRESSION);
		return vlFalse;
	}

	if(sLevel < VTF_AUX_COMPRESSION_LEVEL_DEFAULT || sLevel > VTF_AUX_COMPRESSION_LEVEL_MAX)
	{
		this->Error.SetFormatted("Auxiliary compression level %d is out of the %d to %d range.", sLevel, VTF_AUX_COMPRESSION_LEVEL_DEFAULT, VTF_AUX_COMPRESSION_LEVEL_MAX);
		return vlFalse;
	}

	if(this->sAuxCompressionLevel != sLevel)
	{
		this->sAuxCompressionLevel = sLevel;
		this->DestroyAuxCompression();
	}

	return vlTrue;
}

vlShort CVTFFile::GetAuxCompressionMethod() const
{
	if(!this->GetSupportsAuxCompression())
		return AUX_COMPRESSION_METHOD_DEFLATE;

	return this->sAuxCompressionMethod;
}

vlBool CVTFFile::SetAuxCompressionMethod(vlShort sMethod)
{
	if(!this->GetSupportsAuxCompression())
	{
		this->Error.SetFormatted("Auxiliary compression requires VTF file version v%d.%d and up.", VTF_MAJOR_VERSION, VTF_MINOR_VERSION_MIN_AUX_COMPRESSION);
		return vlFalse;
	}

	if(sMethod != AUX_COMPRESSION_METHOD_DEFLATE && sMethod != AUX_COMPRESSION_METHOD_ZSTD)
	{
		this->Error.SetFormatted("Unsupported auxiliary compression method %d.", sMethod);
		return vlFalse;
	}

	if(this->sAuxCompressionMethod != sMethod)
	{
		this->sAuxCompressionMethod = sMethod;
		this->DestroyAuxCompression();
	}

	return vlTrue;
}

vlBool CVTFFile::TruncateMipmaps(vlUInt uiMipmapCount)
{
	if(!this->IsLoaded() || !this->GetHasImage())
	{
		this->Error.Set("No image to remove mipmaps from.");
		return vlFalse;
	}

	if(uiMipmapCount == 0 || uiMipmapCount > this->Header->MipCount)
	{
		this->Error.SetFormatted("Mipmap count %u is out of the 1 to %u range.", uiMipmapCount, (vlUInt)this->Header->MipCount);
		return vlFalse;
	}

	if(uiMipmapCount == this->Header->MipCount)
		return vlTrue;

	vlUInt uiNewSize = this->ComputeImageSize(this->Header->Width, this->Header->Height, this->Header->Depth, uiMipmapCount, this->Header->ImageFormat) * this->GetFrameCount() * this->GetFaceCount();
	assert(uiNewSize <= this->uiImageBufferSize);

	vlByte *lpNewImageData = new vlByte[uiNewSize];
	memcpy(lpNewImageData, this->lpImageData + (this->uiImageBufferSize - uiNewSize), uiNewSize);

	delete []this->lpImageData;
	this->lpImageData = lpNewImageData;
	this->uiImageBufferSize = uiNewSize;
	this->Header->MipCount = (vlByte)uiMipmapCount;

	// Gotta redo it
	this->DestroyAuxCompression();

	return vlTrue;
}

//
// GenerateMipmaps()
// Generate mipmaps from the first mipmap level.
//
vlBool CVTFFile::GenerateMipmaps(VTFMipmapFilter MipmapFilter, vlBool bSRGB)
{
	if(!this->IsLoaded())
		return vlFalse;

	if(this->Header->MipCount == 0)
		return vlTrue;

	vlUInt uiFrameCount = this->GetFrameCount();
	vlUInt uiFaceCount = this->GetFaceCount();

	for(vlUInt i = 0; i < uiFrameCount; i++)
	{
		for(vlUInt j = 0; j < uiFaceCount; j++)
		{
			if(!this->GenerateMipmaps(i, j, MipmapFilter, bSRGB))
			{
				return vlFalse;
			}
		}
	}

	return vlTrue;
}

//
// GenerateMipmaps()
// Generate mipmaps from the first mipmap level of the specified frame and face.
//
vlBool CVTFFile::GenerateMipmaps(vlUInt uiFace, vlUInt uiFrame, VTFMipmapFilter MipmapFilter, vlBool bSRGB)
{
	if(!this->IsLoaded())
		return vlFalse;

#ifdef USE_NVDXT
	if(this->lpImageData == 0)
	{
		this->Error.Set("No image data to generate mipmaps from.");
		return vlFalse;
	}

	if(this->Header->Depth > 1)
	{
		this->Error.Set("Mipmap generation for depth textures is not supported.");
		return vlFalse;
	}

	assert(MipmapFilter >= 0 && MipmapFilter < MIPMAP_FILTER_COUNT);

	if(this->Header->MipCount == 1)
	{
		return vlTrue;
	}

	// The mipmap callback NVMipmapCallback() will call ConvertFromRGBA8888() which will use the
	// NVDXT lib to compress the image data if it is in a DXT format.  This is bad!!!  The
	// nvDXTcompressRGBA() function only seems to be able to handle one call at a time and since
	// we made a call for the mipmap generation the thing will crash.  Hence all this DXT nonsense.
	// This took me a LONG time to figure out!  Go NVidia docs...
	// Sidenote: this could very well cause problems in multithreaded applications!

	// Get the format to generate mipmaps to.
	VTFImageFormat MipmapImageFormat;
	switch(this->Header->ImageFormat)
	{
	case IMAGE_FORMAT_DXT1:
	case IMAGE_FORMAT_DXT1_ONEBITALPHA:
	case IMAGE_FORMAT_DXT3:
	case IMAGE_FORMAT_DXT5:
		MipmapImageFormat = this->Header->ImageFormat;
		break;
	default:
		MipmapImageFormat = IMAGE_FORMAT_RGBA8888;
		break;
	}

	nvCompressionOptions Options = nvCompressionOptions();

	SNVCompressionUserData UserData = SNVCompressionUserData(this, uiFace, uiFrame, 0, MipmapImageFormat);

	// Don't generate mipmaps.
	Options.mipMapGeneration = kGenerateMipMaps;

	Options.mipFilterType = (nvMipFilterTypes)MipmapFilter;

	// Set the format.
	switch(uiDXTQuality)
	{
	case DXT_QUALITY_LOW:
		Options.quality = kQualityFastest;
		break;
	case DXT_QUALITY_MEDIUM:
		Options.quality = kQualityNormal;
		break;
	case DXT_QUALITY_HIGH:
		Options.quality = kQualityProduction;
		break;
	case DXT_QUALITY_HIGHEST:
		Options.quality = kQualityHighest;
		break;
	}
	switch(MipmapImageFormat)
	{
	case IMAGE_FORMAT_DXT1:
		Options.textureFormat = kDXT1;
		Options.bForceDXT1FourColors = true;
		break;
	case IMAGE_FORMAT_DXT1_ONEBITALPHA:
		Options.bBinaryAlpha = true;
		Options.bForceDXT1FourColors = true;
		Options.textureFormat = kDXT1a;
		break;
	case IMAGE_FORMAT_DXT3:
		Options.textureFormat = kDXT3;
		break;
	case IMAGE_FORMAT_DXT5:
		Options.textureFormat = kDXT5;
		break;
	case IMAGE_FORMAT_RGBA8888:
		Options.textureFormat = k8888;
		Options.bSwapRB = true;
		break;
	}

	if(MipmapImageFormat != IMAGE_FORMAT_RGBA8888)
	{
		// nvDXTcompressRGBA() fails on widths or heights of 1 or 2 so rescale those images.
		if(this->Header->Width < 4)
		{
			Options.rescaleImageType = kRescalePreScale;
			Options.rescaleImageFilter = kMipFilterPoint;
			Options.scaleX = 4.0f;
		}

		if(this->Header->Height < 4)
		{
			Options.rescaleImageType = kRescalePreScale;
			Options.rescaleImageFilter = kMipFilterPoint;
			Options.scaleY = 4.0f;
		}
	}

	// The UserData struct gets passed to our callback.
	Options.user_data = &UserData;

	vlByte *lpImageData = new vlByte[this->ComputeImageSize(this->Header->Width, this->Header->Height, 1, IMAGE_FORMAT_RGBA8888)];

	if(!this->ConvertToRGBA8888(this->GetData(uiFace, uiFrame, 0, 0), lpImageData, this->Header->Width, this->Header->Height, this->GetDecodeFormat(), &this->ConvertOptions, &this->Error))
	{
		delete []lpImageData;

		return vlFalse;
	}

	if(!nvDXTCompressWrapper(lpImageData, this->Header->Width, this->Header->Height, &Options, NVWriteCallback))
	{
		delete []lpImageData;

		return vlFalse;
	}

	delete []lpImageData;

	return vlTrue;
#else
	this->Error.Set("NVDXT support required for CVTFFile::GenerateMipmaps().");
	return vlFalse;
#endif
}

//
// GenerateThumbnail()
// We should have a mipmap that matches the thumbnail size.  This function finds it and
// copies it over to the mipmap data, converting it if need be.
//
vlBool CVTFFile::GenerateThumbnail(vlBool bSRGB)
{
	if(!this->IsLoaded())
		return vlFalse;

	if(!this->GetHasThumbnail())
	{
		this->Error.Set("VTF file does not have a thumbnail.");
		return vlFalse;
	}

	if(this->lpImageData == 0)
	{
		this->Error.Set("No image data to generate thumbnail from.");
		return vlFalse;
	}

	// Find a mipmap that matches the size of the thumbnail.
	for(vlUInt i = 0; i < this->Header->MipCount; i++)
	{
		vlUInt uiMipmapWidth, uiMipmapHeight, uiMipmapDepth;
		CVTFFile::ComputeMipmapDimensions(this->Header->Width, this->Header->Height, 1, i, uiMipmapWidth, uiMipmapHeight, uiMipmapDepth);

		if(uiMipmapWidth == (vlUInt)this->Header->LowResImageWidth && uiMipmapHeight == (vlUInt)this->Header->LowResImageHeight)
		{
			// Check if it is the same format (in which case copy it) otherwise convert
			// it to the right format and copy it.
			if(this->Header->ImageFormat == this->Header->LowResImageFormat)
			{
				this->SetThumbnailData(this->GetData(0, 0, 0, i));
			}
			else
			{
				if(!CVTFFile::Convert(this->GetData(0, 0, 0, i), this->GetThumbnailData(), uiMipmapWidth, uiMipmapHeight, this->Header->ImageFormat, this->Header->LowResImageFormat, &this->ConvertOptions, &this->Error))
				{
					return vlFalse;
				}
			}
			return vlTrue;
		}
	}

	// We don't have a matching mipmap (maybe we have no mipmaps) so generate one.
	vlByte *lpImageData = new vlByte[CVTFFile::ComputeImageSize(this->Header->Width, this->Header->Height, 1, IMAGE_FORMAT_RGBA8888)];
	vlByte *lpThumbnailImageData = new vlByte[CVTFFile::ComputeImageSize(this->Header->LowResImageWidth, this->Header->LowResImageHeight, 1, IMAGE_FORMAT_RGBA8888)];

	if(!CVTFFile::ConvertToRGBA8888(this->GetData(0, 0, 0, 0), lpImageData, this->Header->Width, this->Header->Height, this->GetDecodeFormat(), &this->ConvertOptions, &this->Error))
	{
		delete []lpImageData;
		delete []lpThumbnailImageData;

		return vlFalse;
	}

	if(!CVTFFile::Resize(lpImageData, lpThumbnailImageData, this->Header->Width, this->Header->Height, this->Header->LowResImageWidth, this->Header->LowResImageHeight, MIPMAP_FILTER_CATROM, bSRGB, &this->Error))
	{
		delete []lpImageData;
		delete []lpThumbnailImageData;

		return vlFalse;
	}

	if(!CVTFFile::ConvertFromRGBA8888(lpThumbnailImageData, this->GetThumbnailData(), this->Header->LowResImageWidth, this->Header->LowResImageHeight, this->Header->LowResImageFormat, &this->ConvertOptions, &this->Error))
	{
		delete []lpImageData;
		delete []lpThumbnailImageData;

		return vlFalse;
	}

	delete []lpImageData;
	delete []lpThumbnailImageData;

	//this->Error.Set("VTF file does not have a mipmap that matches the thumbnail size.");
	return vlTrue;
}

//
// GenerateNormalMap()
// Convert the first level mipmap of each frame to a normal map.
//
vlBool CVTFFile::GenerateNormalMap(VTFKernelFilter KernelFilter, VTFHeightConversionMethod HeightConversionMethod, VTFNormalAlphaResult NormalAlphaResult)
{
	if(!this->IsLoaded())
		return vlFalse;

	vlUInt uiFrameCount = this->GetFrameCount();

	for(vlUInt i = 0; i < uiFrameCount; i++)
	{
		if(!this->GenerateNormalMap(i, KernelFilter, HeightConversionMethod, NormalAlphaResult))
		{
			return vlFalse;
		}
	}

	return vlTrue;
}

//
// GenerateNormalMap()
// Convert the first level mipmap of the specified frame to a normal map.
//
vlBool CVTFFile::GenerateNormalMap(vlUInt uiFrame, VTFKernelFilter KernelFilter, VTFHeightConversionMethod HeightConversionMethod, VTFNormalAlphaResult NormalAlphaResult)
{
	if(!this->IsLoaded())
		return vlFalse;

	if(this->Header->Flags & TEXTUREFLAGS_ENVMAP)
	{
		this->Error.Set("Image is an enviroment map.");
		return vlFalse;
	}

	if(this->lpImageData == 0)
	{
		this->Error.Set("No image data to generate normal map from.");
		return vlFalse;
	}

	vlByte *lpData = this->GetData(0, uiFrame, 0, 0);

	// Will hold frame's converted image data.
	vlByte *lpSource = new vlByte[this->ComputeImageSize(this->Header->Width, this->Header->Height, 1, IMAGE_FORMAT_RGBA8888)];

	// Get the frame's image data.
	if(!this->ConvertToRGBA8888(lpData, lpSource, this->Header->Width, this->Header->Height, this->GetDecodeFormat(), &this->ConvertOptions, &this->Error))
	{
		delete []lpSource;

		return vlFalse;
	}

	// Will hold normal image data.
	//vlByte *lpDest = new vlByte[this->ComputeImageSize(this->Header->Width, this->Header->Height, IMAGE_FORMAT_RGBA8888)];

	//delete []lpSource;

	// Set the frame's image data.
	if(!this->ConvertFromRGBA8888(lpSource/*lpDest*/, lpData, this->Header->Width, this->Header->Height, this->Header->ImageFormat, &this->ConvertOptions, &this->Error))
	{
		delete []lpSource;	// Moved from above.
		//delete []lpDest;

		return vlFalse;
	}

	delete []lpSource;	// Moved from above.
	//delete []lpDest;

	return vlTrue;
}

// Simple struct for holding face data for SphereMap rendering
// -----------------------------------------------------------
struct SphereMapFace
{
	vlUInt *buf;			// pointer to the address where the image data is.
	Vector u, v, n, o;		// vectors for plane equations
};

// Define our faces and vectors (don't moan about the order!)
// ----------------------------------------------------------
SphereMapFace SFace[6] =
{
	{0, {0, 0, -1}, {0, 1, 0}, {-1, 0, 0}, {-0.5, -0.5, 0.5}},	// left (lf)
	{0, {1, 0, 0}, {0, 1, 0}, {0, 0, -1}, {-0.5, -0.5, -0.5}},	// down (dn)
	{0, {0, 0, 1}, {0, 1, 0}, {1, 0, 0}, {0.5, -0.5, -0.5}}, 	// right (rt)
	{0, {-1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.5, -0.5, 0.5}},	// up (up)
	{0, {1, 0, 0}, {0, 0, 1}, {0, 1, 0}, {-0.5, 0.5, -0.5}},	// front (ft)
	{0,	{1, 0, 0}, {0, 0, -1}, {0, -1, 0}, {-0.5, -0.5, 0.5}}	// back (bk)
};

// Normalised pixel colour struct
// ------------------------------
struct NColour
{
	vlSingle r, g, b;
};

//
// GenerateSphereMap()
// Generate a sphere map from the first six faces (the cube map) of an enviroment map.
//
vlBool CVTFFile::GenerateSphereMap()
{
	if(!this->IsLoaded())
		return vlFalse;

	if(!(this->Header->Flags & TEXTUREFLAGS_ENVMAP))
	{
		this->Error.Set("Image is not an enviroment map.");
		return vlFalse;
	}

	if(this->Header->StartFrame == 0xffff)
	{
		this->Error.Set("Enviroment map does not have a sphere map.");
		return vlFalse;
	}

	if(this->lpImageData == 0)
	{
		this->Error.Set("No image data to generate sphere map from.");
		return vlFalse;
	}

	vlUInt uiWidth = (vlUInt)this->Header->Width;
	vlUInt uiHeight = (vlUInt)this->Header->Height;

	// lets go!
	vlByte *lpImageData[6] = { 0, 0, 0, 0, 0, 0 };  					// 6 pointers to memory for our faces.
	vlByte *lpSphereMapData = 0;					// SphereMap buffer
	vlUInt map[6] = {2, 0, 5, 4, 3, 1};		// used to remap valves face order to my face order.
	vlUInt samples = 4;							// pixel samples for rendering

	vlUInt i, j, x, y, f;
	NColour c, texel, average;
	Vector v, r, p;
	vlSingle s, t, temp, k;

	// load the faces into the buffers and convert as needed
	for( i = 0; i < 6; i ++)
	{
		vlUInt j = map[i];		// Valve face order to my face order map.

		lpImageData[j] = new vlByte[this->ComputeImageSize(uiWidth, uiHeight, 1, IMAGE_FORMAT_RGBA8888)];

		if(!this->ConvertToRGBA8888(this->GetData(0, i, 0, 0), lpImageData[j], uiWidth, uiHeight, this->GetDecodeFormat(), &this->ConvertOptions, &this->Error))
		{
			for(vlUInt l = 0; l < 6; l++)
				delete[] lpImageData[l];

			this->Error.Set("Could not convert source to RGBA8888 format");
			return vlFalse;
		}
		SFace[j].buf = (vlUInt *)lpImageData[j];	// save the address
	}

	// Assuming at this point our faces have loaded fine, create a buffer for the SphereMap
	lpSphereMapData = new vlByte[this->ComputeImageSize(uiWidth, uiHeight, 1, IMAGE_FORMAT_RGBA8888)];

	// At this point we need to flip 4 of the faces as follows as their "Valve" orientation
	// is different to what the SphereMap rendering code needs.
	// up - flip horizontal
	// rt - flip horizontal
	// ft - flip vertical
	// bk - flip vertical

	this->MirrorImage(lpImageData[0], this->Header->Width, this->Header->Height);
	this->MirrorImage(lpImageData[2], this->Header->Width, this->Header->Height);
	this->MirrorImage(lpImageData[3], this->Header->Width, this->Header->Height);
	this->FlipImage(lpImageData[4], this->Header->Width, this->Header->Height);
	this->FlipImage(lpImageData[5], this->Header->Width, this->Header->Height);

	// disable conversion warning
	//#pragma warning(disable: 4244)

	// calculate the average colour for the forward face
	// using just the forward face is quicker and seems fairly
	// consistent with what Valves own SphereMaps look like.
	vlUInt uiAvgR = 0, uiAvgG = 0, uiAvgB = 0;
	vlUInt uiPixelCount = uiWidth * uiHeight;

	vlByte *src = lpImageData[3];	// 3 = up or forward face
	vlByte *lpSourceEnd = src + (uiWidth * uiHeight * 4);

	for( ; src < lpSourceEnd; src += 4)
	{
		uiAvgR += src[0];
		uiAvgG += src[1];
		uiAvgB += src[2];
	}

	uiAvgR /= uiPixelCount;
	uiAvgG /= uiPixelCount;
	uiAvgB /= uiPixelCount;

	// the value here is 1/255 - we're normalising the RGBs.
	average.r = 0.003921f * (vlSingle)uiAvgR;
	average.g = 0.003921f * (vlSingle)uiAvgG;
	average.b = 0.003921f * (vlSingle)uiAvgB;

	vlByte *lpSphereMapDataPointer = lpSphereMapData;

	// Calculate sphere-map by rendering a perfectly reflective solid sphere.
	for (y = 0; y < uiHeight; y++)
	{
		for (x = 0; x < uiWidth; x++)
		{
			texel.r = texel.g = texel.b = 0.0f;

			for (j = 0; j < samples; j++)
			{
				s = ((vlSingle)x + (vlSingle)drand48()) / (vlSingle)uiWidth - 0.5f;
				t = ((vlSingle)y + (vlSingle)drand48()) / (vlSingle)uiHeight - 0.5f;
				temp = s * s + t * t;

				//point not on sphere so use the average colour
				if (temp >= 0.25f)
				{
					texel.r += average.r;
					texel.g += average.g;
					texel.b += average.b;
					continue;
				}

				//get point on sphere
				p.x = s;
				p.y = t;
				p.z = (vlSingle)sqrt(0.25f - temp);
				VecScale(&p, 2.0f);

				//ray from infinity (eyepoint) to surface
				v.x = 0.0f;
				v.y = 0.0f;
				v.z = 1.0f;

				//get reflected ray
				VecReflect(&p, &v, &r);

				//Intersect reflected ray with cube
				f = Intersect(&r);
				k = VecDot(&SFace[f].o, &SFace[f].n) / VecDot(&r, &SFace[f].n);
				VecScale(&r, k);
				VecSub(&r, &SFace[f].o, &v);

				//Get texture map-indices
				s = VecDot(&v, &SFace[f].u);
				t = VecDot(&v, &SFace[f].v);

				//Sample to get color
				SphereMapFace *pf = &SFace[f];
				vlUInt xpos, ypos;
				vlByte *p;

				xpos = (vlUInt)(s * (vlSingle)uiWidth);
				ypos = (vlUInt)(t * (vlSingle)uiHeight);

				p = (vlByte *)&pf->buf[ypos * uiWidth + xpos];
				c.r = (vlSingle)p[0] / 255.0f;
				c.g = (vlSingle)p[1] / 255.0f;
				c.b = (vlSingle)p[2] / 255.0f;

				texel.r += c.r;
				texel.g += c.g;
				texel.b += c.b;
			}

			// punch the pixel into our SphereMap image buffer
			lpSphereMapDataPointer[0] = (vlByte)(255.0f * texel.r / (vlSingle)samples);
			lpSphereMapDataPointer[1] = (vlByte)(255.0f * texel.g / (vlSingle)samples);
			lpSphereMapDataPointer[2] = (vlByte)(255.0f * texel.b / (vlSingle)samples);
			lpSphereMapDataPointer[3] = 0xff;
			lpSphereMapDataPointer += 4;
		}
	}

	//#pragma warning(default: 4244)

	if (!this->ConvertFromRGBA8888(lpSphereMapData,
									this->GetData(0, CUBEMAP_FACE_SPHERE_MAP, 0, 0),
									this->Header->Width,
									this->Header->Height,
									this->Header->ImageFormat,
									&this->ConvertOptions,
									&this->Error) )
	{
		for(i = 0; i < 6; i++)
		{
			delete[] lpImageData[i];
		}
		delete[] lpSphereMapData;

		return vlFalse;
	};

	// delete the memory buffers
	for(i = 0; i < 6; i++)
	{
		delete[] lpImageData[i];
	}
	delete[] lpSphereMapData;

	return vlTrue;
}

//
// ComputeReflectivity()
// Compute the reflectivity value of the texture using all faces and frames.
//
vlBool CVTFFile::ComputeReflectivity()
{
	if(!this->IsLoaded())
		return vlFalse;

	if(this->lpImageData == 0)
	{
		this->Error.Set("No image data to compute reflectivity from.");

		return vlFalse;
	}

	this->Header->Reflectivity[0] = 0.0f;
	this->Header->Reflectivity[1] = 0.0f;
	this->Header->Reflectivity[2] = 0.0f;

    vlByte *lpImageData = new vlByte[this->ComputeImageSize(this->Header->Width, this->Header->Height, 1, IMAGE_FORMAT_RGBA8888)];

	vlUInt uiFrameCount = this->GetFrameCount();
	vlUInt uiFaceCount = this->GetFaceCount();
	vlUInt uiSliceCount = this->GetDepth();

    for(vlUInt uiFrame = 0; uiFrame < uiFrameCount; uiFrame++)
    {
        for(vlUInt uiFace = 0; uiFace < uiFaceCount; uiFace++)
        {
			for(vlUInt uiSlice = 0; uiSlice < uiSliceCount; uiSlice++)
			{
				if(!this->ConvertToRGBA8888(this->GetData(uiFrame, uiFace, uiSlice, 0), lpImageData, this->Header->Width, this->Header->Height, this->GetDecodeFormat(), &this->ConvertOptions, &this->Error))
				{
					delete []lpImageData;

					return vlFalse;
				}

				vlSingle sX, sY, sZ;
				this->ComputeImageReflectivity(lpImageData, this->Header->Width, this->Header->Height, sX, sY, sZ);

				this->Header->Reflectivity[0] += sX;
				this->Header->Reflectivity[1] += sY;
				this->Header->Reflectivity[2] += sZ;
			}
        }
    }

	vlSingle sInverse = 1.0f / (vlSingle)(uiFrameCount * uiFaceCount * uiSliceCount);

	this->Header->Reflectivity[0] *= sInverse;
	this->Header->Reflectivity[1] *= sInverse;
	this->Header->Reflectivity[2] *= sInverse;

	delete []lpImageData;

	return vlTrue;
}

// Array which holds information about our image format
// (taken from imageloader.cpp, Valve Source SDK)
//------------------------------------------------------
static const SVTFImageFormatInfo VTFImageFormatInfoUnknown = { "Unknown", 0, 0, 0, 0, 0, 0, vlFalse, vlFalse };
static const SVTFImageFormatInfo VTFImageFormatInfo[] =
{
	{ "RGBA8888",			 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGBA8888,
	{ "ABGR8888",			 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_ABGR8888,
	{ "RGB888",				 24,  3,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGB888,
	{ "BGR888",				 24,  3,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGR888,
	{ "RGB565",				 16,  2,  5,  6,  5,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGB565,
	{ "I8",					  8,  1,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_I8,
	{ "IA88",				 16,  2,  0,  0,  0,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_IA88
	{ "P8",					  8,  1,  0,  0,  0,  0, vlFalse, vlFalse },		// IMAGE_FORMAT_P8
	{ "A8",					  8,  1,  0,  0,  0,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_A8
	{ "RGB888 Bluescreen",	 24,  3,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGB888_BLUESCREEN
	{ "BGR888 Bluescreen",	 24,  3,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGR888_BLUESCREEN
	{ "ARGB8888",			 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_ARGB8888
	{ "BGRA8888",			 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGRA8888
	{ "DXT1",				  4,  0,  0,  0,  0,  0,  vlTrue,  vlTrue },		// IMAGE_FORMAT_DXT1
	{ "DXT3",				  8,  0,  0,  0,  0,  8,  vlTrue,  vlTrue },		// IMAGE_FORMAT_DXT3
	{ "DXT5",				  8,  0,  0,  0,  0,  8,  vlTrue,  vlTrue },		// IMAGE_FORMAT_DXT5
	{ "BGRX8888",			 32,  4,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGRX8888
	{ "BGR565",				 16,  2,  5,  6,  5,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGR565
	{ "BGRX5551",			 16,  2,  5,  5,  5,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGRX5551
	{ "BGRA4444",			 16,  2,  4,  4,  4,  4, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGRA4444
	{ "DXT1 One Bit Alpha",	  4,  0,  0,  0,  0,  1,  vlTrue,  vlTrue },		// IMAGE_FORMAT_DXT1_ONEBITALPHA
	{ "BGRA5551",			 16,  2,  5,  5,  5,  1, vlFalse,  vlTrue },		// IMAGE_FORMAT_BGRA5551
	{ "UV88",				 16,  2,  8,  8,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_UV88
	{ "UVWQ8888",			 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_UVWQ8899
	{ "RGBA16161616F",	     64,  8, 16, 16, 16, 16, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGBA16161616F
	{ "RGBA16161616",	     64,  8, 16, 16, 16, 16, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGBA16161616
	{ "UVLX8888",			 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_UVLX8888
	{ "R32F",				 32,  4, 32,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_R32F
	{ "RGB323232F",			 96, 12, 32, 32, 32,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGB323232F
	{ "RGBA32323232F",		128, 16, 32, 32, 32, 32, vlFalse,  vlTrue },		// IMAGE_FORMAT_RGBA32323232F
	{ "nVidia DST16",		 16,  2,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_NV_DST16
	{ "nVidia DST24",		 24,  3,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_NV_DST24
	{ "nVidia INTZ",		 32,  4,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_NV_INTZ
	{ "nVidia RAWZ",		 32,  4,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_NV_RAWZ
	{ "ATI DST16",			 16,  2,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_ATI_DST16
	{ "ATI DST24",			 24,  3,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_ATI_DST24
	{ "nVidia NULL",		 32,  4,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_NV_NULL
	{ "ATI2N",				  8,  0,  0,  0,  0,  0,  vlTrue,  vlTrue },		// IMAGE_FORMAT_ATI2N
	{ "ATI1N",				  4,  0,  0,  0,  0,  0,  vlTrue,  vlTrue },		// IMAGE_FORMAT_ATI1N
	/*
	{ "Xbox360 DST16",		 16,  0,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_X360_DST16
	{ "Xbox360 DST24",		 24,  0,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_X360_DST24
	{ "Xbox360 DST24F",		 24,  0,  0,  0,  0,  0, vlFalse , vlTrue },		// IMAGE_FORMAT_X360_DST24F
	{ "Linear BGRX8888",	 32,  4,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_BGRX8888
	{ "Linear RGBA8888",     32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_RGBA8888
	{ "Linear ABGR8888",	 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_ABGR8888
	{ "Linear ARGB8888",	 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_ARGB8888
	{ "Linear BGRA8888",	 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_BGRA8888
	{ "Linear RGB888",		 24,  3,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_RGB888
	{ "Linear BGR888",		 24,  3,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_BGR888
	{ "Linear BGRX5551",	 16,  2,  5,  5,  5,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_BGRX5551
	{ "Linear I8",			  8,  1,  0,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_I8
	{ "Linear RGBA16161616", 64,  8, 16, 16, 16, 16, vlFalse,  vlTrue },		// IMAGE_FORMAT_LINEAR_RGBA16161616
	{ "LE BGRX8888",         32,  4,  8,  8,  8,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_LE_BGRX8888
	{ "LE BGRA8888",		 32,  4,  8,  8,  8,  8, vlFalse,  vlTrue },		// IMAGE_FORMAT_LE_BGRA8888
	*/
	{ "Reserved39",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 39
	{ "Reserved40",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 40
	{ "Reserved41",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 41
	{ "Reserved42",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 42
	{ "Reserved43",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 43
	{ "Reserved44",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 44
	{ "Reserved45",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 45
	{ "Reserved46",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 46
	{ "Reserved47",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 47
	{ "Reserved48",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 48
	{ "Reserved49",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 49
	{ "Reserved50",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 50
	{ "Reserved51",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 51
	{ "Reserved52",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 52
	{ "Reserved53",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 53
	{ "Reserved54",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 54
	{ "Reserved55",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 55
	{ "Reserved56",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 56
	{ "Reserved57",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 57
	{ "Reserved58",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 58
	{ "Reserved59",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 59
	{ "Reserved60",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 60
	{ "Reserved61",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 61
	{ "Reserved62",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 62
	{ "Reserved63",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 63
	{ "Reserved64",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 64
	{ "Reserved65",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 65
	{ "Reserved66",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 66
	{ "Reserved67",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 67
	{ "Reserved68",			  0,  0,  0,  0,  0,  0, vlFalse, vlFalse },		// 68
	{ "R8",					  8,  1,  8,  0,  0,  0, vlFalse,  vlTrue },		// IMAGE_FORMAT_R8
	{ "BC7",				  8,  0,  0,  0,  0,  8,  vlTrue,  vlTrue },		// IMAGE_FORMAT_BC7
	{ "BC6H_SIGNED",		  8,  0, 16, 16, 16,  0,  vlTrue,  vlTrue },		// IMAGE_FORMAT_BC6H
	{ "BC6H_UNSIGNED",		  8,  0, 16, 16, 16,  0,  vlTrue,  vlTrue },		// IMAGE_FORMAT_BC6H_UNSIGNED
	{ "BC5",				  8,  0,  0,  0,  0,  0,  vlTrue,  vlTrue },		// IMAGE_FORMAT_BC5
	{ "BC4",				  4,  0,  0,  0,  0,  0,  vlTrue,  vlTrue }			// IMAGE_FORMAT_BC4
};

SVTFImageFormatInfo const &CVTFFile::GetImageFormatInfo(VTFImageFormat ImageFormat)
{
	if(ImageFormat >= 0 && ImageFormat < IMAGE_FORMAT_COUNT)
	{
		return VTFImageFormatInfo[ImageFormat];
	}
	else
	{
		return VTFImageFormatInfoUnknown;
	}
}

//------------------------------------------------------------------------------------
// ComputeImageSize(vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat ImageFormat)
//
// Returns how many bytes are needed to store an image of width * height in the chosen
// image format. If bMipMaps is true, the total will reflect the space needed to store
// the original image plus all the mipmaps down to a size of 1 x 1
//------------------------------------------------------------------------------------
vlUInt CVTFFile::ComputeImageSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, VTFImageFormat ImageFormat)
{
	switch(ImageFormat)
	{
	case IMAGE_FORMAT_DXT1:
	case IMAGE_FORMAT_DXT1_ONEBITALPHA:
	case IMAGE_FORMAT_ATI1N:
	case IMAGE_FORMAT_BC4:
		if(uiWidth < 4 && uiWidth > 0)
			uiWidth = 4;

		if(uiHeight < 4 && uiHeight > 0)
			uiHeight = 4;

		return ((uiWidth + 3) / 4) * ((uiHeight + 3) / 4) * 8 * uiDepth;
	case IMAGE_FORMAT_DXT3:
	case IMAGE_FORMAT_DXT5:
	case IMAGE_FORMAT_ATI2N:
	case IMAGE_FORMAT_BC7:
	case IMAGE_FORMAT_BC6H:
	case IMAGE_FORMAT_BC6H_UNSIGNED:
	case IMAGE_FORMAT_BC5:
		if(uiWidth < 4 && uiWidth > 0)
			uiWidth = 4;

		if(uiHeight < 4 && uiHeight > 0)
			uiHeight = 4;

		return ((uiWidth + 3) / 4) * ((uiHeight + 3) / 4) * 16 * uiDepth;
	default:
		return uiWidth * uiHeight * uiDepth * CVTFFile::GetImageFormatInfo(ImageFormat).uiBytesPerPixel;
	}
}

//
// ComputeImageSize();
// Gets the size in bytes of the data needed to store an image of size uiWidth x uiHeight
// with uiMipmaps mipmap levels and ImageFormat format.
//
vlUInt CVTFFile::ComputeImageSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmaps, VTFImageFormat ImageFormat)
{
	if(ImageFormat == IMAGE_FORMAT_NONE)
		return 0;

	vlUInt uiImageSize = 0;

	assert(uiWidth != 0 && uiHeight != 0 && uiDepth != 0);

	for(vlUInt i = 0; i < uiMipmaps; i++)
	{
		uiImageSize += CVTFFile::ComputeImageSize(uiWidth, uiHeight, uiDepth, ImageFormat);

		uiWidth >>= 1;
		uiHeight >>= 1;
		uiDepth >>= 1;

		if(uiWidth < 1)
			uiWidth = 1;

		if(uiHeight < 1)
			uiHeight = 1;

		if(uiDepth < 1)
			uiDepth = 1;
	}

	return uiImageSize;
}

//
// ComputeMipmapCount();
// Gets the number of mipmaps an image of size uiWidth x uiHeight will have including
// the mipmap of size uiWidth x uiHeight.
//
vlUInt CVTFFile::ComputeMipmapCount(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth)
{
	vlUInt uiCount = 0;

	assert(uiWidth != 0 && uiHeight != 0 && uiDepth != 0);

	while(vlTrue)
	{
		uiCount++;

		uiWidth >>= 1;
		uiHeight >>= 1;
		uiDepth >>= 1;

		if(uiWidth == 0 && uiHeight == 0 && uiDepth == 0)
			break;

		/*if(uiWidth < 1)
			uiWidth = 1;

		if(uiHeight < 1)
			uiHeight = 1;

		if(uiDepth < 1)
			uiDepth = 1;*/
	}

	return uiCount;
}

//-----------------------------------------------------------------------------
// ComputeMIPMapDimensions( vlInt iMipLevel, vlInt *pMipWidth, vlInt *pMipHeight )
//
// Computes the dimensions of a particular mip level
//-----------------------------------------------------------------------------
vlVoid CVTFFile::ComputeMipmapDimensions(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmapLevel, vlUInt &uiMipmapWidth, vlUInt &uiMipmapHeight, vlUInt &uiMipmapDepth)
{
	// don't shift more than the type bits (undefined)
	if(uiMipmapLevel >= sizeof(vlUInt) * 8)
	{
		uiMipmapWidth = uiMipmapHeight = uiMipmapDepth = 1;
		return;
	}

	// work out the width/height by taking the orignal dimension
	// and bit shifting them down uiMipmapLevel times
	uiMipmapWidth = uiWidth >> uiMipmapLevel;
	uiMipmapHeight = uiHeight >> uiMipmapLevel;
	uiMipmapDepth = uiDepth >> uiMipmapLevel;

	// stop the dimension being less than 1 x 1
	if(uiMipmapWidth < 1)
		uiMipmapWidth = 1;

	if(uiMipmapHeight < 1)
		uiMipmapHeight = 1;

	if(uiMipmapDepth < 1)
		uiMipmapDepth = 1;
}

//-----------------------------------------------------------------------------
// ComputeMIPSize( vlInt iMipLevel, VTFImageFormat fmt )
//
// Computes the size (in bytes) of a single mipmap of a single face of a single frame
//-----------------------------------------------------------------------------
vlUInt CVTFFile::ComputeMipmapSize(vlUInt uiWidth, vlUInt uiHeight, vlUInt uiDepth, vlUInt uiMipmapLevel, VTFImageFormat ImageFormat)
{
	// figure out the width/height of this MIP level
	vlUInt uiMipmapWidth, uiMipmapHeight, uiMipmapDepth;
	CVTFFile::ComputeMipmapDimensions(uiWidth, uiHeight, uiDepth, uiMipmapLevel, uiMipmapWidth, uiMipmapHeight, uiMipmapDepth);

	// return the memory requirements
	return CVTFFile::ComputeImageSize(uiMipmapWidth, uiMipmapHeight, uiMipmapDepth, ImageFormat);
}

//---------------------------------------------------------------------------------
// ComputeDataOffset(vlUInt uiFrame, vlUInt uiFace, vlUInt uiMipLevel, VTFImageFormat ImageFormat)
//
// Returns the offset in our HiResDataBuffer of the data for an image at the
// chose frame, face, and mip level. Frame number starts at 0, Face starts at 0
// MIP level 0 is the largest moving up to MIP count-1 for the smallest
// To get the first, and largest image, you would use 0, 0, 0
//---------------------------------------------------------------------------------
vlUInt CVTFFile::ComputeDataOffset(vlUInt uiFrame, vlUInt uiFace, vlUInt uiSlice, vlUInt uiMipLevel, VTFImageFormat ImageFormat) const
{
	vlUInt uiOffset = 0;

	vlUInt uiFrameCount = this->GetFrameCount();
	vlUInt uiFaceCount = this->GetFaceCount();
	vlUInt uiSliceCount = this->GetDepth();
	vlUInt uiMipCount = this->GetMipmapCount();

	if(uiFrame >= uiFrameCount)
	{
		uiFrame = uiFrameCount - 1;
	}

	if(uiFace >= uiFaceCount)
	{
		uiFace = uiFaceCount - 1;
	}

	if(uiSlice >= uiSliceCount)
	{
		uiSlice = uiSliceCount - 1;
	}

	if(uiMipLevel >= uiMipCount)
	{
		uiMipLevel = uiMipCount - 1;
	}

	// Transverse past all frames and faces of each mipmap (up to the requested one).
	for(vlInt i = (vlInt)uiMipCount - 1; i > (vlInt)uiMipLevel; i--)
	{
		uiOffset += this->ComputeMipmapSize(this->Header->Width, this->Header->Height, this->Header->Depth, i, ImageFormat) * uiFrameCount * uiFaceCount;
	}

	vlUInt uiTemp1 = this->ComputeMipmapSize(this->Header->Width, this->Header->Height, this->Header->Depth, uiMipLevel, ImageFormat);
	vlUInt uiTemp2 = this->ComputeMipmapSize(this->Header->Width, this->Header->Height, 1, uiMipLevel, ImageFormat);

	// Transverse past requested frames and faces of requested mipmap.
	uiOffset += uiTemp1 * uiFrame * uiFaceCount * uiSliceCount;
	uiOffset += uiTemp1 * uiFace * uiSliceCount;
	uiOffset += uiTemp2 * uiSlice;

	assert(uiOffset < this->uiImageBufferSize);

	return uiOffset;
}

//-----------------------------------------------------------------------------------------------------
// ConvertToRGBA8888( vlByte *src, vlByte *dst, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat )
//
// Converts data from the source format to RGBA8888 format. Data is read from *src
// and written to *dst. Width and height are needed to it knows how much data to process
//-----------------------------------------------------------------------------------------------------
vlBool CVTFFile::ConvertToRGBA8888(vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat, const SVTFConvertOptions *pConvertOptions, Diagnostics::CError *pError)
{
	return CVTFFile::Convert(lpSource, lpDest, uiWidth, uiHeight, SourceFormat, IMAGE_FORMAT_RGBA8888, pConvertOptions, pError);
}

//-----------------------------------------------------------------------------------------------------
// Rounds a dimension up to a whole 4x4 compression block, matching the padding ComputeImageSize() accounts for
//-----------------------------------------------------------------------------------------------------
static vlUInt BlockAlign(vlUInt uiSize)
{
	return uiSize < 4 ? 4 : ((uiSize + 3) & ~3u);
}

//-----------------------------------------------------------------------------------------------------
// DecompressDXTn(vlByte *src, vlByte *dst, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat)
//
// Converts data from a block compressed format (DXTn, BC7) to RGBA8888 format. Data is read from *src
// and written to *dst. Width and height are needed to it knows how much data to process
//-----------------------------------------------------------------------------------------------------
vlBool CVTFFile::DecompressDXTn(vlByte *src, vlByte *dst, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;
	vlBool bHDRSource = GetUncompressedFormat( SourceFormat ) == IMAGE_FORMAT_RGBA16161616F;

	// block compressed formats work on 4x4 blocks
	// so images whose dimensions are not a multiple of four are stored padded out to whole blocks
	vlUInt uiPaddedWidth = BlockAlign( uiWidth ), uiPaddedHeight = BlockAlign( uiHeight );

	if( uiPaddedWidth != uiWidth || uiPaddedHeight != uiHeight )
	{
		vlUInt uiPixelSize = bHDRSource ? 8 : 4;

		std::vector<vlByte> Padded( uiPaddedWidth * uiPaddedHeight * uiPixelSize );

		if( !CVTFFile::DecompressDXTn( src, Padded.data(), uiPaddedWidth, uiPaddedHeight, SourceFormat, pError ) )
		{
			return vlFalse;
		}

		for( vlUInt i = 0; i < uiHeight; i++ )
		{
			memcpy( dst + i * uiWidth * uiPixelSize, Padded.data() + i * uiPaddedWidth * uiPixelSize, uiWidth * uiPixelSize );
		}

		return vlTrue;
	}

	CMP_Texture srcTexture = {0};
	srcTexture.dwSize     = sizeof( srcTexture );
	srcTexture.dwWidth    = uiWidth;
	srcTexture.dwHeight   = uiHeight;
	srcTexture.dwPitch    = 0;
	srcTexture.format     = GetCMPFormat( SourceFormat, false );
	srcTexture.dwDataSize = CMP_CalculateBufferSize( &srcTexture );
	srcTexture.pData      = (CMP_BYTE*) src;

	CMP_CompressOptions options = {0};
	options.dwSize        = sizeof(options);
	options.fquality      = 1.0f;
	options.dwnumThreads  = 0;
	options.bDXT1UseAlpha = SourceFormat == IMAGE_FORMAT_DXT1_ONEBITALPHA;

	vlBool bHDR = GetUncompressedFormat( SourceFormat ) == IMAGE_FORMAT_RGBA16161616F;

	CMP_Texture destTexture = {0};
	destTexture.dwSize     = sizeof( destTexture );
	destTexture.dwWidth    = uiWidth;
	destTexture.dwHeight   = uiHeight;
	destTexture.dwPitch    = ( bHDR ? 8 : 4 ) * uiWidth;
	destTexture.format     = bHDR ? CMP_FORMAT_RGBA_16F : CMP_FORMAT_RGBA_8888;
	destTexture.dwDataSize = destTexture.dwPitch * uiHeight;
	destTexture.pData      = (CMP_BYTE*) dst;

	CMP_ERROR cmp_status;
	{
		std::lock_guard<std::mutex> Lock(CompressonatorMutex);
		cmp_status = CMP_ConvertTexture( &srcTexture, &destTexture, &options, NULL );
	}
	if (cmp_status != CMP_OK)
	{
		Error.Set( GetCMPErrorString( cmp_status ) );
		return vlFalse;
	}

	return vlTrue;
}

//
// ConvertFromRGBA8888()
// Convert input image data (lpSource) to output image data (lpDest) of format DestFormat.
//
vlBool CVTFFile::ConvertFromRGBA8888(vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat DestFormat, const SVTFConvertOptions *pConvertOptions, Diagnostics::CError *pError)
{
	return CVTFFile::Convert(lpSource, lpDest, uiWidth, uiHeight, IMAGE_FORMAT_RGBA8888, DestFormat, pConvertOptions, pError);
}

//
// CompressDXTn()
// Compress input image data (lpSource) to output image data (lpDest) of format DestFormat
// where DestFormat is a block compressed format (DXTn, BC7).  Uses Compressonator.
//
vlBool CVTFFile::CompressDXTn(vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat DestFormat, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;
	vlBool bHDR = GetUncompressedFormat( DestFormat ) == IMAGE_FORMAT_RGBA16161616F;

	// pad images whose dimensions are not a multiple of four out to whole 4x4 blocks
	vlUInt uiPaddedWidth = BlockAlign( uiWidth ), uiPaddedHeight = BlockAlign( uiHeight );

	if( uiPaddedWidth != uiWidth || uiPaddedHeight != uiHeight )
	{
		vlUInt uiPixelSize = bHDR ? 8 : 4;

		std::vector<vlByte> Padded( uiPaddedWidth * uiPaddedHeight * uiPixelSize );

		for( vlUInt i = 0; i < uiPaddedHeight; i++ )
		{
			const vlByte *pSourceRow = lpSource + ( i < uiHeight ? i : uiHeight - 1 ) * uiWidth * uiPixelSize;
			vlByte *pDestRow = Padded.data() + i * uiPaddedWidth * uiPixelSize;

			memcpy( pDestRow, pSourceRow, uiWidth * uiPixelSize );

			for( vlUInt j = uiWidth; j < uiPaddedWidth; j++ )
			{
				memcpy( pDestRow + j * uiPixelSize, pSourceRow + ( uiWidth - 1 ) * uiPixelSize, uiPixelSize );
			}
		}

		return CVTFFile::CompressDXTn( Padded.data(), lpDest, uiPaddedWidth, uiPaddedHeight, DestFormat, pError );
	}

	CMP_Texture srcTexture = {0};
	srcTexture.dwSize     = sizeof( srcTexture );
	srcTexture.dwWidth    = uiWidth;
	srcTexture.dwHeight   = uiHeight;
	srcTexture.dwPitch    = ( bHDR ? 8 : 4 ) * uiWidth;
	srcTexture.format     = bHDR ? CMP_FORMAT_RGBA_16F : CMP_FORMAT_RGBA_8888;
	srcTexture.dwDataSize = uiHeight * srcTexture.dwPitch;
	srcTexture.pData      = (CMP_BYTE*) lpSource;

	CMP_CompressOptions options = {0};
	options.dwSize        = sizeof(options);
	// BC7 and BC6H at maximum quality are exhaustive and extremely slow
	if(DestFormat == IMAGE_FORMAT_BC7)
		options.fquality  = 0.1f;
	else if(DestFormat == IMAGE_FORMAT_BC6H || DestFormat == IMAGE_FORMAT_BC6H_UNSIGNED)
		options.fquality  = 0.05f;
	else
		options.fquality  = 1.0f;
	options.dwnumThreads  = 0;
	options.bDXT1UseAlpha = DestFormat == IMAGE_FORMAT_DXT1_ONEBITALPHA;
	options.nAlphaThreshold = 128;

	CMP_Texture destTexture = {0};
	destTexture.dwSize     = sizeof( destTexture );
	destTexture.dwWidth    = uiWidth;
	destTexture.dwHeight   = uiHeight;
	destTexture.dwPitch    = 0;
	destTexture.format     = GetCMPFormat( DestFormat, false );
	destTexture.dwDataSize = CMP_CalculateBufferSize( &destTexture );
	destTexture.pData      = (CMP_BYTE*) lpDest;

	CMP_ERROR cmp_status;
	{
		std::lock_guard<std::mutex> Lock(CompressonatorMutex);
		cmp_status = CMP_ConvertTexture( &srcTexture, &destTexture, &options, NULL );
	}
	if (cmp_status != CMP_OK)
	{
		Error.Set( GetCMPErrorString( cmp_status ) );
		return vlFalse;
	}

	return vlTrue;
}

typedef vlVoid (*TransformProc)(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A);

static vlVoid ToLuminance(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A)
{
	R = G = B = (vlUInt16)(Options.sLuminanceWeightR * (vlSingle)R + Options.sLuminanceWeightG * (vlSingle)G + Options.sLuminanceWeightB * (vlSingle)B);
}

static vlVoid FromLuminance(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A)
{
	B = G = R;
}

static vlVoid ToBlueScreen(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A)
{
	if(A == 0x0000)
	{
		R = Options.uiBlueScreenMaskR;
		G = Options.uiBlueScreenMaskG;
		B = Options.uiBlueScreenMaskB;
	}
	A = 0xffff;
}

static vlVoid FromBlueScreen(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A)
{
	if(R == Options.uiBlueScreenMaskR && G == Options.uiBlueScreenMaskG && B == Options.uiBlueScreenMaskB)
	{
		R = Options.uiBlueScreenClearR;
		G = Options.uiBlueScreenClearG;
		B = Options.uiBlueScreenClearB;
		A = 0x0000;
	}
	else
	{
		A = 0xffff;
	}
}

static inline vlSingle FP16ToFP32(vlUInt16 input)
{
	const vlUInt32 uiF32Bias = 127;
	const vlUInt32 uiF16Bias = 15;
	const vlSingle sMaxFloat16Bits = 65504.0f;

	struct
	{
		vlUInt16 uiMantissa : 10;
		vlUInt16 uiExponent : 5;
		vlUInt16 uiSign : 1;
	} fp16;
	std::memcpy(&fp16, &input, sizeof(vlUInt16));

	if (fp16.uiExponent == 31)
	{
		if (fp16.uiMantissa == 0) // Check for Infinity
			return sMaxFloat16Bits * ((fp16.uiSign == 1) ? -1.0f : 1.0f);
		else if (fp16.uiMantissa != 0) // Check for NaN
			return 0.0f;
	}

	if (fp16.uiExponent == 0 && fp16.uiMantissa != 0)
	{
		// Denorm...
		const vlSingle sHalfDenorm = 1.0f / vlSingle(1 << 14);
		const vlSingle sMantissa   = vlSingle(fp16.uiMantissa) / vlSingle(1 << 10);
		const vlSingle sSign       = fp16.uiSign ? -1.0f : 1.0f;

		return sSign * sMantissa * sHalfDenorm;
	}
	else
	{
		const vlUInt32 uiMantissa = fp16.uiMantissa;
		const vlUInt32 uiExponent = fp16.uiExponent != 0
			? fp16.uiExponent - uiF16Bias + uiF32Bias
			: 0;
		const vlUInt32 uiSign     = fp16.uiSign;

		vlUInt32 uiBits = (uiMantissa << 13) | (uiExponent << 23) | (uiSign << 31);
		vlSingle sValue;
		std::memcpy(&sValue, &uiBits, sizeof(sValue));
		return sValue;
	}
}

// A very very basic Reinhard implementation for
// previewing cubemaps...
// (Feel free to use something better with proper luminance
// and a white point!)
static vlSingle Reinhard(vlSingle sValue)
{
    return sValue / (1.0f + sValue);
}

static vlVoid ToFP16(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A)
{
}

static vlUInt16 FP16ToUnorm(vlUInt16 uiValue, vlSingle sExposure)
{
	vlSingle sValue = FP16ToFP32(uiValue);

	sValue *= sExposure;
	sValue = Reinhard(sValue);
	sValue *= 65535.0f;
	sValue = std::min(std::max(sValue, 0.0f), 65535.0f);
	return (vlUInt16) sValue;
}

static vlVoid FromFP16(const SVTFConvertOptions &Options, vlUInt16& R, vlUInt16& G, vlUInt16& B, vlUInt16& A)
{
	R = FP16ToUnorm(R, Options.sFP16HDRExposure);
	G = FP16ToUnorm(G, Options.sFP16HDRExposure);
	B = FP16ToUnorm(B, Options.sFP16HDRExposure);
	A = FP16ToUnorm(A, Options.sFP16HDRExposure);
}

typedef struct tagSVTFImageConvertInfo
{
	vlUInt	uiBitsPerPixel;			// Format bytes per pixel.
	vlUInt	uiBytesPerPixel;		// Format bytes per pixel.
	vlUInt	uiRBitsPerPixel;		// Format conversion red bits per pixel.  0 for N/A.
	vlUInt	uiGBitsPerPixel;		// Format conversion green bits per pixel.  0 for N/A.
	vlUInt	uiBBitsPerPixel;		// Format conversion blue bits per pixel.  0 for N/A.
	vlUInt	uiABitsPerPixel;		// Format conversion alpha bits per pixel.  0 for N/A.
	vlInt	iR;						// "Red" index.
	vlInt	iG;						// "Green" index.
	vlInt	iB;						// "Blue" index.
	vlInt	iA;						// "Alpha" index.
	vlBool	bIsCompressed;			// Format is compressed (DXT).
	vlBool	bIsSupported;			// Format is supported by VTFLib.
	TransformProc pToTransform;		// Custom transform to function.
	TransformProc pFromTransform;	// Custom transform from function.
	VTFImageFormat Format;
} SVTFImageConvertInfo;

static const SVTFImageConvertInfo VTFImageConvertInfo[] =
{
	{	 32,  4,  8,  8,  8,  8,	 0,	 1,	 2,	 3,	vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_RGBA8888},
	{	 32,  4,  8,  8,  8,  8,	 3,	 2,	 1,	 0, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_ABGR8888},
	{	 24,  3,  8,  8,  8,  0,	 0,	 1,	 2,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_RGB888},
	{	 24,  3,  8,  8,  8,  0,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGR888},
	{	 16,  2,  5,  6,  5,  0,	 0,	 1,	 2,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_RGB565},
	{	  8,  1,  8,  8,  8,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	ToLuminance,	FromLuminance,	IMAGE_FORMAT_I8},
	{	 16,  2,  8,  8,  8,  8,	 0,	-1,	-1,	 1, vlFalse,  vlTrue,	ToLuminance,	FromLuminance,	IMAGE_FORMAT_IA88},
	{	  8,  1,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_P8},
	{ 	  8,  1,  0,  0,  0,  8,	-1,	-1,	-1,	 0, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_A8},
	{ 	 24,  3,  8,  8,  8,  8,	 0,	 1,	 2,	-1, vlFalse,  vlTrue,	ToBlueScreen,	FromBlueScreen,	IMAGE_FORMAT_RGB888_BLUESCREEN},
	{ 	 24,  3,  8,  8,  8,  8,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	ToBlueScreen,	FromBlueScreen,	IMAGE_FORMAT_BGR888_BLUESCREEN},
	{ 	 32,  4,  8,  8,  8,  8,	 1,	 2,	 3,	 0, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_ARGB8888},
	{ 	 32,  4,  8,  8,  8,  8,	 2,	 1,	 0,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGRA8888},
	{ 	  4,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_DXT1},
	{ 	  8,  0,  0,  0,  0,  8,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_DXT3},
	{ 	  8,  0,  0,  0,  0,  8,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_DXT5},
	{ 	 32,  4,  8,  8,  8,  0,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGRX8888},
	{ 	 16,  2,  5,  6,  5,  0,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGR565},
	{ 	 16,  2,  5,  5,  5,  0,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGRX5551},
	{ 	 16,  2,  4,  4,  4,  4,	 2,	 1,	 0,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGRA4444},
	{ 	  4,  0,  0,  0,  0,  1,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_DXT1_ONEBITALPHA},
	{ 	 16,  2,  5,  5,  5,  1,	 2,	 1,	 0,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BGRA5551},
	{ 	 16,  2,  8,  8,  0,  0,	 0,	 1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_UV88},
	{ 	 32,  4,  8,  8,  8,  8,	 0,	 1,	 2,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_UVWQ8888},
	{    64,  8, 16, 16, 16, 16,	 0,	 1,	 2,	 3, vlFalse,  vlTrue,	ToFP16,	FromFP16,	IMAGE_FORMAT_RGBA16161616F},
	{	 64,  8, 16, 16, 16, 16,	 0,	 1,	 2,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_RGBA16161616},
	{ 	 32,  4,  8,  8,  8,  8,	 0,	 1,	 2,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_UVLX8888},
	{ 	 32,  4, 32,  0,  0,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_R32F},
	{ 	 96, 12, 32, 32, 32,  0,	 0,	 1,	 2,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_RGB323232F},
	{	128, 16, 32, 32, 32, 32,	 0,	 1,	 2,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_RGBA32323232F},
	{    16,  2, 16,  0,  0,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_NV_DST16},
	{	 24,  3, 24,  0,  0,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_NV_DST24},
	{	 32,  4,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NV_INTZ},
	{	 24,  3,  0,  0,  0,  0,    -1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NV_RAWZ},
	{	 16,  2, 16,  0,  0,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_ATI_DST16},
	{	 24,  3, 24,  0,  0,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_ATI_DST24},
	{	 32,  4,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NV_NULL},
	{     8,  0,  0,  0,  0,  0,	-1, -1, -1, -1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_ATI2N},
	{	  4,  0,  0,  0,  0,  0,	-1, -1, -1, -1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_ATI1N}/*,
	{	 16,  2, 16,  0,  0,  0,	 0, -1, -1, -1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_X360_DST16},
	{	 24,  3, 24,  0,  0,  0,	 0, -1, -1, -1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_X360_DST24},
	{	 24,  3,  0,  0,  0,  0,	-1, -1, -1, -1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_X360_DST24F},
	{ 	 32,  4,  8,  8,  8,  0,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_BGRX8888},
	{	 32,  4,  8,  8,  8,  8,	 0,	 1,	 2,	 3,	vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_RGBA8888},
	{	 32,  4,  8,  8,  8,  8,	 3,	 2,	 1,	 0, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_ABGR8888},
	{ 	 32,  4,  8,  8,  8,  8,	 1,	 2,	 3,	 0, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_ARGB8888},
	{ 	 32,  4,  8,  8,  8,  8,	 2,	 1,	 0,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_BGRA8888},
	{	 32,  4,  8,  8,  8,  8,	 0,	 1,	 2,	-1,	vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_RGB888},
	{	 32,  4,  8,  8,  8,  8,	 2,	 1,	 0,	-1,	vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_BGR888},
	{ 	 16,  2,  5,  5,  5,  0,	 2,	 1,	 0,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_BGRX5551},
	{	  8,  1,  8,  8,  8,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	ToLuminance,	FromLuminance,	IMAGE_FORMAT_LINEAR_I8},
	{	 64,  8, 16, 16, 16, 16,	 0,	 1,	 2,	 3, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_LINEAR_RGBA16161616}*/,
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 39
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 40
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 41
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 42
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 43
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 44
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 45
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 46
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 47
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 48
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 49
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 50
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 51
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 52
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 53
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 54
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 55
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 56
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 57
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 58
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 59
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 60
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 61
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 62
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 63
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 64
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 65
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 66
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 67
	{	  0,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1, vlFalse, vlFalse,	NULL,	NULL,		IMAGE_FORMAT_NONE},	// 68
	{	  8,  1,  8,  0,  0,  0,	 0,	-1,	-1,	-1, vlFalse,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_R8},
	{	  8,  0,  0,  0,  0,  8,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BC7},
	{	  8,  0, 16, 16, 16,  0,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BC6H},
	{	  8,  0, 16, 16, 16,  0,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BC6H_UNSIGNED},
	{	  8,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BC5},
	{	  4,  0,  0,  0,  0,  0,	-1,	-1,	-1,	-1,  vlTrue,  vlTrue,	NULL,	NULL,		IMAGE_FORMAT_BC4}
};

// Mask for a channel of uiBitsPerPixel bits
template<typename T>
static T GetChannelMask(vlUInt uiBitsPerPixel)
{
	const vlUInt uiTypeBits = (vlUInt)(sizeof(T) * 8);

	if(uiBitsPerPixel == 0)
		return (T)0;

	if(uiBitsPerPixel >= uiTypeBits)
		return (T)(~0);

	return (T)((T)(~0) >> (uiTypeBits - uiBitsPerPixel));
}

// Get each channels shift and mask (for encoding and decoding).
template<typename T>
vlVoid GetShiftAndMask(const SVTFImageConvertInfo& Info, T &uiRShift, T &uiGShift, T &uiBShift, T &uiAShift, T &uiRMask, T &uiGMask, T &uiBMask, T &uiAMask)
{
	if(Info.iR >= 0)
	{
		if(Info.iG >= 0 && Info.iG < Info.iR)
			uiRShift += (T)Info.uiGBitsPerPixel;

		if(Info.iB >= 0 && Info.iB < Info.iR)
			uiRShift += (T)Info.uiBBitsPerPixel;

		if(Info.iA >= 0 && Info.iA < Info.iR)
			uiRShift += (T)Info.uiABitsPerPixel;

		uiRMask = GetChannelMask<T>(Info.uiRBitsPerPixel); // Mask is for down shifted values.
	}

	if(Info.iG >= 0)
	{
		if(Info.iR >= 0 && Info.iR < Info.iG)
			uiGShift += (T)Info.uiRBitsPerPixel;

		if(Info.iB >= 0 && Info.iB < Info.iG)
			uiGShift += (T)Info.uiBBitsPerPixel;

		if(Info.iA >= 0 && Info.iA < Info.iG)
			uiGShift += (T)Info.uiABitsPerPixel;

		uiGMask = GetChannelMask<T>(Info.uiGBitsPerPixel);
	}

	if(Info.iB >= 0)
	{
		if(Info.iR >= 0 && Info.iR < Info.iB)
			uiBShift += (T)Info.uiRBitsPerPixel;

		if(Info.iG >= 0 && Info.iG < Info.iB)
			uiBShift += (T)Info.uiGBitsPerPixel;

		if(Info.iA >= 0 && Info.iA < Info.iB)
			uiBShift += (T)Info.uiABitsPerPixel;

		uiBMask = GetChannelMask<T>(Info.uiBBitsPerPixel);
	}

	if(Info.iA >= 0)
	{
		if(Info.iR >= 0 && Info.iR < Info.iA)
			uiAShift += (T)Info.uiRBitsPerPixel;

		if(Info.iG >= 0 && Info.iG < Info.iA)
			uiAShift += (T)Info.uiGBitsPerPixel;

		if(Info.iB >= 0 && Info.iB < Info.iA)
			uiAShift += (T)Info.uiBBitsPerPixel;

		uiAMask = GetChannelMask<T>(Info.uiABitsPerPixel);
	}
}

// Downsample a channel.
template<typename T>
T Shrink(T S, T SourceBits, T DestBits)
{
	if(SourceBits == 0 || DestBits == 0)
		return 0;

	return S >> (SourceBits - DestBits);
}

// Upsample a channel.
template<typename T>
T Expand(T S, T SourceBits, T DestBits)
{
	if(SourceBits == 0 || DestBits == 0)
		return 0;

	T D = 0;

	// Repeat source bit pattern as much as possible.
	while(DestBits >= SourceBits)
	{
		D <<= SourceBits;
		D |= S;
		DestBits -= SourceBits;
	}

	// Add most significant part of source bit pattern to least significant part of dest bit pattern.
	if(DestBits)
	{
		S >>= SourceBits - DestBits;
		D <<= DestBits;
		D |= S;
	}

	return D;
}

// Run custom transformation functions.
template<typename T, typename U>
vlVoid Transform(const SVTFConvertOptions &Options, TransformProc pTransform1, TransformProc pTransform2, T SR, T SG, T SB, T SA, T SRBits, T SGBits, T SBBits, T SABits, U& DR, U& DG, U& DB, U& DA, U DRBits, U DGBits, U DBBits, U DABits)
{
	vlUInt16 TR, TG, TB, TA;

	// Expand from source to 16 bits for transform functions.
	SRBits && SRBits < 16 ? TR = (vlUInt16)Expand<T>(SR, SRBits, 16) : TR = (vlUInt16)SR;
	SGBits && SGBits < 16 ? TG = (vlUInt16)Expand<T>(SG, SGBits, 16) : TG = (vlUInt16)SG;
	SBBits && SBBits < 16 ? TB = (vlUInt16)Expand<T>(SB, SBBits, 16) : TB = (vlUInt16)SB;
	SABits && SABits < 16 ? TA = (vlUInt16)Expand<T>(SA, SABits, 16) : TA = (vlUInt16)SA;

	// Source transform then dest transform.
	if(pTransform1)
		pTransform1(Options, TR, TG, TB, TA);
	if(pTransform2)
		pTransform2(Options, TR, TG, TB, TA);

	// Shrink to dest from 16 bits.
	DRBits && DRBits < 16 ? DR = (U)Shrink<vlUInt16>(TR, 16, (vlUInt16)DRBits) : DR = (U)TR;
	DGBits && DGBits < 16 ? DG = (U)Shrink<vlUInt16>(TG, 16, (vlUInt16)DGBits) : DG = (U)TG;
	DBBits && DBBits < 16 ? DB = (U)Shrink<vlUInt16>(TB, 16, (vlUInt16)DBBits) : DB = (U)TB;
	DABits && DABits < 16 ? DA = (U)Shrink<vlUInt16>(TA, 16, (vlUInt16)DABits) : DA = (U)TA;
}

// Convert source to dest using required storage requirments (hence the template).
template<typename T, typename U>
vlBool ConvertTemplated(vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, const SVTFImageConvertInfo& SourceInfo, const SVTFImageConvertInfo& DestInfo, const SVTFConvertOptions &Options)
{
	vlUInt16 uiSourceRShift = 0, uiSourceGShift = 0, uiSourceBShift = 0, uiSourceAShift = 0;
	vlUInt16 uiSourceRMask = 0, uiSourceGMask = 0, uiSourceBMask = 0, uiSourceAMask = 0;

	vlUInt16 uiDestRShift = 0, uiDestGShift = 0, uiDestBShift = 0, uiDestAShift = 0;
	vlUInt16 uiDestRMask = 0, uiDestGMask = 0, uiDestBMask = 0, uiDestAMask = 0;

	GetShiftAndMask<vlUInt16>(SourceInfo, uiSourceRShift, uiSourceGShift, uiSourceBShift, uiSourceAShift, uiSourceRMask, uiSourceGMask, uiSourceBMask, uiSourceAMask);
	GetShiftAndMask<vlUInt16>(DestInfo, uiDestRShift, uiDestGShift, uiDestBShift, uiDestAShift, uiDestRMask, uiDestGMask, uiDestBMask, uiDestAMask);

	vlByte *lpSourceEnd = lpSource + (uiWidth * uiHeight * SourceInfo.uiBytesPerPixel);
	for(; lpSource < lpSourceEnd; lpSource += SourceInfo.uiBytesPerPixel, lpDest += DestInfo.uiBytesPerPixel)
	{
		// read source into single variable
		vlUInt i;
		T Source = 0;
		for(i = 0; i < SourceInfo.uiBytesPerPixel; i++)
		{
			Source |= (T)lpSource[i] << ((T)i * 8);
		}

		vlUInt16 SR = 0, SG = 0, SB = 0, SA = ~0;
		vlUInt16 DR = 0, DG = 0, DB = 0, DA = ~0;	// default values

		// read source values
		if(uiSourceRMask)
			SR = (vlUInt16)(Source >> (T)uiSourceRShift) & uiSourceRMask;	// isolate R channel

		if(uiSourceGMask)
			SG = (vlUInt16)(Source >> (T)uiSourceGShift) & uiSourceGMask;	// isolate G channel

		if(uiSourceBMask)
			SB = (vlUInt16)(Source >> (T)uiSourceBShift) & uiSourceBMask;	// isolate B channel

		if(uiSourceAMask)
			SA = (vlUInt16)(Source >> (T)uiSourceAShift) & uiSourceAMask;	// isolate A channel

		if(SourceInfo.pFromTransform || DestInfo.pToTransform)
		{
			// transform values
			Transform<vlUInt16, vlUInt16>(Options, SourceInfo.pFromTransform, DestInfo.pToTransform, SR, SG, SB, SA, SourceInfo.uiRBitsPerPixel, SourceInfo.uiGBitsPerPixel, SourceInfo.uiBBitsPerPixel, SourceInfo.uiABitsPerPixel, DR, DG, DB, DA, DestInfo.uiRBitsPerPixel, DestInfo.uiGBitsPerPixel, DestInfo.uiBBitsPerPixel, DestInfo.uiABitsPerPixel);
		}
		else
		{
			// default value transform
			if(uiSourceRMask && uiDestRMask)
			{
				if(DestInfo.uiRBitsPerPixel < SourceInfo.uiRBitsPerPixel)	// downsample
					DR = Shrink<vlUInt16>(SR, SourceInfo.uiRBitsPerPixel, DestInfo.uiRBitsPerPixel);
				else if(DestInfo.uiRBitsPerPixel > SourceInfo.uiRBitsPerPixel)	// upsample
					DR = Expand<vlUInt16>(SR, SourceInfo.uiRBitsPerPixel, DestInfo.uiRBitsPerPixel);
				else
					DR = SR;
			}

			if(uiSourceGMask && uiDestGMask)
			{
				if(DestInfo.uiGBitsPerPixel < SourceInfo.uiGBitsPerPixel)	// downsample
					DG = Shrink<vlUInt16>(SG, SourceInfo.uiGBitsPerPixel, DestInfo.uiGBitsPerPixel);
				else if(DestInfo.uiGBitsPerPixel > SourceInfo.uiGBitsPerPixel)	// upsample
					DG = Expand<vlUInt16>(SG, SourceInfo.uiGBitsPerPixel, DestInfo.uiGBitsPerPixel);
				else
					DG = SG;
			}

			if(uiSourceBMask && uiDestBMask)
			{
				if(DestInfo.uiBBitsPerPixel < SourceInfo.uiBBitsPerPixel)	// downsample
					DB = Shrink<vlUInt16>(SB, SourceInfo.uiBBitsPerPixel, DestInfo.uiBBitsPerPixel);
				else if(DestInfo.uiBBitsPerPixel > SourceInfo.uiBBitsPerPixel)	// upsample
					DB = Expand<vlUInt16>(SB, SourceInfo.uiBBitsPerPixel, DestInfo.uiBBitsPerPixel);
				else
					DB = SB;
			}

			if(uiSourceAMask && uiDestAMask)
			{
				if(DestInfo.uiABitsPerPixel < SourceInfo.uiABitsPerPixel)	// downsample
					DA = Shrink<vlUInt16>(SA, SourceInfo.uiABitsPerPixel, DestInfo.uiABitsPerPixel);
				else if(DestInfo.uiABitsPerPixel > SourceInfo.uiABitsPerPixel)	// upsample
					DA = Expand<vlUInt16>(SA, SourceInfo.uiABitsPerPixel, DestInfo.uiABitsPerPixel);
				else
					DA = SA;
			}
		}

		// write source to single variable
		U Dest = ((U)(DR & uiDestRMask) << (U)uiDestRShift) | ((U)(DG & uiDestGMask) << (U)uiDestGShift) | ((U)(DB & uiDestBMask) << (U)uiDestBShift) | ((U)(DA & uiDestAMask) << (U)uiDestAShift);
		for(i = 0; i < DestInfo.uiBytesPerPixel; i++)
		{
			lpDest[i] = (vlByte)((Dest >> ((T)i * 8)) & 0xff);
		}
	}

	return vlTrue;
}

// Based on https://www.corsix.org/content/converting-fp32-to-fp16
static inline vlUInt16 FP32ToFP16(vlSingle sValue)
{
	vlUInt32 uiBits;
	std::memcpy(&uiBits, &sValue, sizeof(uiBits));

	vlUInt32 uiSign = (uiBits >> 16) & 0x8000;
	vlInt iExponent = (vlInt)((uiBits >> 23) & 0xff) - 127;
	vlUInt32 uiMantissa = uiBits & 0x007fffff;

	if(iExponent == 128)
	{
		// Inf or NaN
		return (vlUInt16)(uiSign | (uiMantissa != 0 ? 0 : 0x7bff));
	}

	if(iExponent > 15)
	{
		// Too large
		return (vlUInt16)(uiSign | 0x7bff);
	}

	if(iExponent < -14)
	{
		// Denormalized or too small
		vlInt iShift = -14 - iExponent;

		if(iShift > 10)
		{
			return (vlUInt16)uiSign;
		}

		uiMantissa = (uiMantissa | 0x00800000) >> (iShift + 13);

		return (vlUInt16)(uiSign | uiMantissa);
	}

	return (vlUInt16)(uiSign | (vlUInt32)((iExponent + 15) << 10) | (uiMantissa >> 13));
}

//
// ConvertToRGBA32F()
// Converts image data of any format into RGBA 32 bit float data.
//
static vlBool ConvertToRGBA32F(vlByte *lpSource, vlSingle *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat, const SVTFConvertOptions &Options, Diagnostics::CError *pError)
{
	const vlUInt uiPixels = uiWidth * uiHeight;

	switch(SourceFormat)
	{
	case IMAGE_FORMAT_RGBA32323232F:
		memcpy(lpDest, lpSource, uiPixels * 4 * sizeof(vlSingle));
		return vlTrue;
	case IMAGE_FORMAT_RGB323232F:
	{
		const vlSingle *lpSourceF = (const vlSingle *)lpSource;

		for(vlUInt i = 0; i < uiPixels; i++)
		{
			lpDest[i * 4 + 0] = lpSourceF[i * 3 + 0];
			lpDest[i * 4 + 1] = lpSourceF[i * 3 + 1];
			lpDest[i * 4 + 2] = lpSourceF[i * 3 + 2];
			lpDest[i * 4 + 3] = 1.0f;
		}

		return vlTrue;
	}
	case IMAGE_FORMAT_R32F:
	{
		const vlSingle *lpSourceF = (const vlSingle *)lpSource;

		for(vlUInt i = 0; i < uiPixels; i++)
		{
			lpDest[i * 4 + 0] = lpSourceF[i];
			lpDest[i * 4 + 1] = 0.0f;
			lpDest[i * 4 + 2] = 0.0f;
			lpDest[i * 4 + 3] = 1.0f;
		}

		return vlTrue;
	}
	case IMAGE_FORMAT_RGBA16161616F:
	{
		const vlUInt16 *lpSourceH = (const vlUInt16 *)lpSource;

		for(vlUInt i = 0; i < uiPixels * 4; i++)
		{
			lpDest[i] = FP16ToFP32(lpSourceH[i]);
		}

		return vlTrue;
	}
	default:
	{
		std::vector<vlByte> Temp(uiPixels * 4);

		if(!CVTFFile::Convert(lpSource, Temp.data(), uiWidth, uiHeight, SourceFormat, IMAGE_FORMAT_RGBA8888, &Options, pError))
		{
			return vlFalse;
		}

		for(vlUInt i = 0; i < uiPixels * 4; i++)
		{
			lpDest[i] = (vlSingle)Temp[i] / 255.0f;
		}

		return vlTrue;
	}
	}
}

//
// ConvertFromRGBA32F()
// Converts RGBA 32 bit float data into any format.
//
static vlBool ConvertFromRGBA32F(const vlSingle *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat DestFormat, const SVTFConvertOptions &Options, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;
	const vlUInt uiPixels = uiWidth * uiHeight;

	switch(DestFormat)
	{
	case IMAGE_FORMAT_RGBA32323232F:
		memcpy(lpDest, lpSource, uiPixels * 4 * sizeof(vlSingle));
		return vlTrue;
	case IMAGE_FORMAT_RGB323232F:
	{
		vlSingle *lpDestF = (vlSingle *)lpDest;

		for(vlUInt i = 0; i < uiPixels; i++)
		{
			lpDestF[i * 3 + 0] = lpSource[i * 4 + 0];
			lpDestF[i * 3 + 1] = lpSource[i * 4 + 1];
			lpDestF[i * 3 + 2] = lpSource[i * 4 + 2];
		}

		return vlTrue;
	}
	case IMAGE_FORMAT_R32F:
	{
		vlSingle *lpDestF = (vlSingle *)lpDest;

		for(vlUInt i = 0; i < uiPixels; i++)
		{
			lpDestF[i] = lpSource[i * 4 + 0];
		}

		return vlTrue;
	}
	case IMAGE_FORMAT_RGBA16161616F:
	{
		vlUInt16 *lpDestH = (vlUInt16 *)lpDest;

		for(vlUInt i = 0; i < uiPixels * 4; i++)
		{
			lpDestH[i] = FP32ToFP16(lpSource[i]);
		}

		return vlTrue;
	}
	default:
	{
		// Tone map down to RGBA8888
		std::vector<vlByte> Temp(uiPixels * 4);

		for(vlUInt i = 0; i < uiPixels; i++)
		{
			for(vlUInt j = 0; j < 4; j++)
			{
				vlSingle sValue = lpSource[i * 4 + j];

				// Ignore alpha channel
				if(j != 3)
				{
					sValue = Reinhard(sValue * Options.sFP16HDRExposure);
				}

				sValue = sValue * 255.0f + 0.5f;
				sValue = std::min(std::max(sValue, 0.0f), 255.0f);

				Temp[i * 4 + j] = (vlByte)sValue;
			}
		}

		return CVTFFile::Convert(Temp.data(), lpDest, uiWidth, uiHeight, IMAGE_FORMAT_RGBA8888, DestFormat, &Options, pError);
	}
	}
}

vlBool CVTFFile::IsFloatFormat(VTFImageFormat Format)
{
	return Format == IMAGE_FORMAT_R32F
		|| Format == IMAGE_FORMAT_RGB323232F
		|| Format == IMAGE_FORMAT_RGBA32323232F;
}

static vlBool IsFloatConvertFormat(VTFImageFormat Format)
{
	return CVTFFile::IsFloatFormat(Format) || Format == IMAGE_FORMAT_RGBA16161616F;
}

vlBool CVTFFile::Convert(vlByte *lpSource, vlByte *lpDest, vlUInt uiWidth, vlUInt uiHeight, VTFImageFormat SourceFormat, VTFImageFormat DestFormat, const SVTFConvertOptions *pConvertOptions, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;

	SVTFConvertOptions DefaultOptions;
	if(pConvertOptions == 0)
	{
		CVTFFile::GetDefaultConvertOptions(DefaultOptions);
		pConvertOptions = &DefaultOptions;
	}
	const SVTFConvertOptions &Options = *pConvertOptions;
	assert(lpSource != 0);
	assert(lpDest != 0);

	assert(SourceFormat >= 0 && SourceFormat < IMAGE_FORMAT_COUNT);
	assert(DestFormat >= 0 && DestFormat < IMAGE_FORMAT_COUNT);

	const SVTFImageConvertInfo& SourceInfo = VTFImageConvertInfo[SourceFormat];
	const SVTFImageConvertInfo& DestInfo = VTFImageConvertInfo[DestFormat];

	if(!SourceInfo.bIsSupported || !DestInfo.bIsSupported)
	{
		Error.Set("Image format conversion not supported.");

		return vlFalse;
	}

	// Optimize common convertions.
	if(SourceFormat == DestFormat)
	{
		memcpy( lpDest, lpSource, CVTFFile::ComputeImageSize(uiWidth, uiHeight, 1, DestFormat));
		return vlTrue;
	}

	if(SourceFormat == IMAGE_FORMAT_RGB888 && DestFormat == IMAGE_FORMAT_RGBA8888)
	{
		vlByte *lpLast = lpSource + CVTFFile::ComputeImageSize(uiWidth, uiHeight, 1, SourceFormat);
		for(; lpSource < lpLast; lpSource += 3, lpDest += 4)
		{
			lpDest[0] = lpSource[0];
			lpDest[1] = lpSource[1];
			lpDest[2] = lpSource[2];
			lpDest[3] = 255;
		}
		return vlTrue;
	}

	if(SourceFormat == IMAGE_FORMAT_RGBA8888 && DestFormat == IMAGE_FORMAT_RGB888)
	{
		vlByte *lpLast = lpSource + CVTFFile::ComputeImageSize(uiWidth, uiHeight, 1, SourceFormat);
		for(; lpSource < lpLast; lpSource += 4, lpDest += 3)
		{
			lpDest[0] = lpSource[0];
			lpDest[1] = lpSource[1];
			lpDest[2] = lpSource[2];
		}
		return vlTrue;
	}

	// Do general convertions.
	if(SourceInfo.bIsCompressed || DestInfo.bIsCompressed)
	{
		VTFImageFormat SourceIntermediateFormat = SourceInfo.bIsCompressed ? GetUncompressedFormat(SourceFormat) : SourceFormat;
		VTFImageFormat DestIntermediateFormat = DestInfo.bIsCompressed ? GetUncompressedFormat(DestFormat) : DestFormat;

		vlByte *lpSourceIntermediate = lpSource;
		vlByte *lpDestIntermediate = lpSource;
		vlBool bResult = vlTrue;

		// decompress the source
		if(SourceInfo.bIsCompressed)
		{
			lpSourceIntermediate = new vlByte[CVTFFile::ComputeImageSize(uiWidth, uiHeight, 1, SourceIntermediateFormat)];
			lpDestIntermediate = lpSourceIntermediate;

			bResult = CVTFFile::DecompressDXTn(lpSource, lpSourceIntermediate, uiWidth, uiHeight, SourceFormat, pError);
		}

		if(bResult)
		{
			if(DestInfo.bIsCompressed)
			{
				// get the source into the uncompressed format the destination codec expects
				if(SourceIntermediateFormat != DestIntermediateFormat)
				{
					lpDestIntermediate = new vlByte[CVTFFile::ComputeImageSize(uiWidth, uiHeight, 1, DestIntermediateFormat)];

					bResult = CVTFFile::Convert(lpSourceIntermediate, lpDestIntermediate, uiWidth, uiHeight, SourceIntermediateFormat, DestIntermediateFormat, &Options, pError);
				}

				if(bResult)
				{
					bResult = CVTFFile::CompressDXTn(lpDestIntermediate, lpDest, uiWidth, uiHeight, DestFormat, pError);
				}
			}
			else
			{
				bResult = CVTFFile::Convert(lpSourceIntermediate, lpDest, uiWidth, uiHeight, SourceIntermediateFormat, DestFormat, &Options, pError);
			}
		}

		// free temp data
		if(lpDestIntermediate != lpSourceIntermediate)
		{
			delete []lpDestIntermediate;
		}

		if(lpSourceIntermediate != lpSource)
		{
			delete []lpSourceIntermediate;
		}

		return bResult;
	}
	else if(IsFloatConvertFormat(SourceFormat) || IsFloatConvertFormat(DestFormat))
	{
		// can only work with these as 32 bit
		std::vector<vlSingle> Temp((size_t)uiWidth * (size_t)uiHeight * 4);
		if(!ConvertToRGBA32F(lpSource, Temp.data(), uiWidth, uiHeight, SourceFormat, Options, pError))
		{
			return vlFalse;
		}

		return ConvertFromRGBA32F(Temp.data(), lpDest, uiWidth, uiHeight, DestFormat, Options, pError);
	}
	else
	{
		// convert from one variable order and bit format to another
		if(SourceInfo.uiBytesPerPixel <= 1)
		{
			if(DestInfo.uiBytesPerPixel <= 1)
				return ConvertTemplated<vlUInt8, vlUInt8>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 2)
				return ConvertTemplated<vlUInt8, vlUInt16>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 4)
				return ConvertTemplated<vlUInt8, vlUInt32>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 8)
				return ConvertTemplated<vlUInt8, vlUInt64>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
		}
		else if(SourceInfo.uiBytesPerPixel <= 2)
		{
			if(DestInfo.uiBytesPerPixel <= 1)
				return ConvertTemplated<vlUInt16, vlUInt8>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 2)
				return ConvertTemplated<vlUInt16, vlUInt16>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 4)
				return ConvertTemplated<vlUInt16, vlUInt32>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 8)
				return ConvertTemplated<vlUInt16, vlUInt64>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
		}
		else if(SourceInfo.uiBytesPerPixel <= 4)
		{
			if(DestInfo.uiBytesPerPixel <= 1)
				return ConvertTemplated<vlUInt32, vlUInt8>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 2)
				return ConvertTemplated<vlUInt32, vlUInt16>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 4)
				return ConvertTemplated<vlUInt32, vlUInt32>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 8)
				return ConvertTemplated<vlUInt32, vlUInt64>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
		}
		else if(SourceInfo.uiBytesPerPixel <= 8)
		{
			if(DestInfo.uiBytesPerPixel <= 1)
				return ConvertTemplated<vlUInt64, vlUInt8>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 2)
				return ConvertTemplated<vlUInt64, vlUInt16>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 4)
				return ConvertTemplated<vlUInt64, vlUInt32>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
			else if(DestInfo.uiBytesPerPixel <= 8)
				return ConvertTemplated<vlUInt64, vlUInt64>(lpSource, lpDest, uiWidth, uiHeight, SourceInfo, DestInfo, Options);
		}
		return vlFalse;
	}

	return vlFalse;
}

// Based on https://github.com/Source-SDK-Archives/source-sdk-2004/blob/master/src_mod/public/imageloader.cpp#L1415
static vlVoid GenerateNiceFilter(vlUInt uiWidthRatio, vlUInt uiHeightRatio, vlUInt uiDiameter, vlSingle *pKernel)
{
	vlUInt uiKernelWidth = uiDiameter * uiWidthRatio;
	vlUInt uiKernelHeight = uiDiameter * uiHeightRatio;

	// This is a NICE filter
	// sinc pi*x * a box from -3 to 3 * sinc ( pi * x/3)
	// where x is the pixel # in the destination (shrunken) image.
	// only problem here is that the NICE filter has a very large kernel
	// (7x7 x wratio x hratio)
	vlSingle sDX = 1.0f / (vlSingle)uiWidthRatio;
	vlSingle sDY = 1.0f / (vlSingle)uiHeightRatio;

	vlSingle sTotal = 0.0f;
	vlSingle sY = -((vlSingle)uiDiameter - sDY) * 0.5f;

	for(vlUInt i = 0; i < uiKernelHeight; i++)
	{
		vlSingle sX = -((vlSingle)uiDiameter - sDX) * 0.5f;

		for(vlUInt j = 0; j < uiKernelWidth; j++)
		{
			vlSingle sValue;
			vlSingle sD = (vlSingle)sqrt(sX * sX + sY * sY);

			if(sD > (vlSingle)uiDiameter * 0.5f)
			{
				sValue = 0.0f;
			}
			else
			{
				vlSingle sT = (vlSingle)M_PI * sD;

				if(sT != 0.0f)
				{
					sValue = ((vlSingle)sin(sT) / sT) * (3.0f * (vlSingle)sin(sT / 3.0f) / sT);
				}
				else
				{
					sValue = 1.0f;
				}

				sTotal += sValue;
			}

			pKernel[i * uiKernelWidth + j] = sValue;
			sX += sDX;
		}

		sY += sDY;
	}

	// normalize
	if(sTotal != 0.0f)
	{
		for(vlUInt i = 0; i < uiKernelWidth * uiKernelHeight; i++)
		{
			pKernel[i] /= sTotal;
		}
	}
}

static vlBool ResizeNice(vlByte *lpSourceRGBA8888, vlByte *lpDestRGBA8888, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, vlBool bSRGB)
{
	const vlUInt uiDiameter = 6;

	vlUInt uiWidthRatio = uiSourceWidth / uiDestWidth;
	vlUInt uiHeightRatio = uiSourceHeight / uiDestHeight;

	vlUInt uiKernelWidth = uiDiameter * uiWidthRatio;
	vlUInt uiKernelHeight = uiDiameter * uiHeightRatio;

	std::vector<vlSingle> Kernel(uiKernelWidth * uiKernelHeight);
	GenerateNiceFilter(uiWidthRatio, uiHeightRatio, uiDiameter, Kernel.data());

	// Compute gamma tables...
	vlSingle sToLinear[256], sFromLinear[4096];

	for(vlUInt i = 0; i < 256; i++)
	{
		vlSingle s = (vlSingle)i / 255.0f;
		sToLinear[i] = bSRGB ? (vlSingle)pow(s, 2.2f) : s;
	}

	for(vlUInt i = 0; i < 4096; i++)
	{
		vlSingle s = (vlSingle)i / 4095.0f;
		sFromLinear[i] = bSRGB ? (vlSingle)pow(s, 1.0f / 2.2f) : s;
	}

	// centered kernel
	vlInt iOffsetX = ((vlInt)uiWidthRatio - (vlInt)uiKernelWidth) / 2;
	vlInt iOffsetY = ((vlInt)uiHeightRatio - (vlInt)uiKernelHeight) / 2;

	for(vlUInt y = 0; y < uiDestHeight; y++)
	{
		for(vlUInt x = 0; x < uiDestWidth; x++)
		{
			vlSingle sAccum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

			for(vlUInt i = 0; i < uiKernelHeight; i++)
			{
				vlInt iSourceY = (vlInt)(y * uiHeightRatio) + iOffsetY + (vlInt)i;
				iSourceY = iSourceY < 0 ? 0 : (iSourceY > (vlInt)uiSourceHeight - 1 ? (vlInt)uiSourceHeight - 1 : iSourceY);

				for(vlUInt j = 0; j < uiKernelWidth; j++)
				{
					vlSingle sWeight = Kernel[i * uiKernelWidth + j];

					if(sWeight == 0.0f)
					{
						continue;
					}

					vlInt iSourceX = (vlInt)(x * uiWidthRatio) + iOffsetX + (vlInt)j;
					iSourceX = iSourceX < 0 ? 0 : (iSourceX > (vlInt)uiSourceWidth - 1 ? (vlInt)uiSourceWidth - 1 : iSourceX);

					vlByte *lpPixel = lpSourceRGBA8888 + ((vlUInt)iSourceY * uiSourceWidth + (vlUInt)iSourceX) * 4;

					sAccum[0] += sWeight * sToLinear[lpPixel[0]];
					sAccum[1] += sWeight * sToLinear[lpPixel[1]];
					sAccum[2] += sWeight * sToLinear[lpPixel[2]];
					sAccum[3] += sWeight * (vlSingle)lpPixel[3] / 255.0f;
				}
			}

			vlByte *lpDest = lpDestRGBA8888 + (y * uiDestWidth + x) * 4;

			for(vlUInt c = 0; c < 3; c++)
			{
				vlSingle s = sAccum[c] < 0.0f ? 0.0f : (sAccum[c] > 1.0f ? 1.0f : sAccum[c]);
				lpDest[c] = (vlByte)(sFromLinear[(vlUInt)(s * 4095.0f + 0.5f)] * 255.0f + 0.5f);
			}

			vlSingle sAlpha = sAccum[3] < 0.0f ? 0.0f : (sAccum[3] > 1.0f ? 1.0f : sAccum[3]);
			lpDest[3] = (vlByte)(sAlpha * 255.0f + 0.5f);
		}
	}

	return vlTrue;
}

static stbir_filter GetSTBFilter(VTFMipmapFilter MipmapFilter)
{
	switch(MipmapFilter)
	{
	case MIPMAP_FILTER_TRIANGLE:
		return STBIR_FILTER_TRIANGLE;
	case MIPMAP_FILTER_QUADRATIC:
	case MIPMAP_FILTER_CUBIC:
		return STBIR_FILTER_CUBICBSPLINE;
	case MIPMAP_FILTER_CATROM:
		return STBIR_FILTER_CATMULLROM;
	case MIPMAP_FILTER_MITCHELL:
		return STBIR_FILTER_MITCHELL;
	default:
		return STBIR_FILTER_BOX;
	}
}

vlBool CVTFFile::Resize(vlByte *lpSourceRGBA8888, vlByte *lpDestRGBA8888, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, VTFMipmapFilter ResizeFilter, vlBool bSRGB, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;
	assert(ResizeFilter >= 0 && ResizeFilter < MIPMAP_FILTER_COUNT);

	// prevent too large of a kernel
	const vlUInt uiMaxNiceRatio = 64;

	if(ResizeFilter == MIPMAP_FILTER_NICE &&
	   uiDestWidth > 0 && uiDestHeight > 0 &&
		// The NICE filter only handles integer ratio downsamples
	   uiSourceWidth % uiDestWidth == 0 && uiSourceHeight % uiDestHeight == 0 &&
	   uiSourceWidth / uiDestWidth <= uiMaxNiceRatio && uiSourceHeight / uiDestHeight <= uiMaxNiceRatio &&
	   !(uiSourceWidth == uiDestWidth && uiSourceHeight == uiDestHeight))
	{
		return ResizeNice(lpSourceRGBA8888, lpDestRGBA8888, uiSourceWidth, uiSourceHeight, uiDestWidth, uiDestHeight, bSRGB);
	}

	if (!stbir_resize_uint8_generic(
		lpSourceRGBA8888, uiSourceWidth, uiSourceHeight, 0,
		lpDestRGBA8888, uiDestWidth, uiDestHeight, 0,
		4, 3, STBIR_FLAG_ALPHA_PREMULTIPLIED, STBIR_EDGE_CLAMP, GetSTBFilter(ResizeFilter), bSRGB ? STBIR_COLORSPACE_SRGB : STBIR_COLORSPACE_LINEAR, NULL))
	{
		Error.Set("Error resizing image.");
		return vlFalse;
	}

	return vlTrue;
}

vlVoid CVTFFile::Normalize(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	vlByte *lpLast = lpImageDataRGBA8888 + ((size_t)uiWidth * (size_t)uiHeight * 4);

	for(vlByte *lpPixel = lpImageDataRGBA8888; lpPixel < lpLast; lpPixel += 4)
	{
		// unpack from [0, 255] to [-1, 1]
		vlSingle sX = (vlSingle)lpPixel[0] * (2.0f / 255.0f) - 1.0f;
		vlSingle sY = (vlSingle)lpPixel[1] * (2.0f / 255.0f) - 1.0f;
		vlSingle sZ = (vlSingle)lpPixel[2] * (2.0f / 255.0f) - 1.0f;

		vlSingle sLength = sqrtf(sX * sX + sY * sY + sZ * sZ);

		if(sLength < 0.00001f)
		{
			// degenerate normal
			sX = 0.0f;
			sY = 0.0f;
			sZ = 1.0f;
		}
		else
		{
			sX /= sLength;
			sY /= sLength;
			sZ /= sLength;
		}

		lpPixel[0] = (vlByte)(std::min(std::max((sX + 1.0f) * (255.0f / 2.0f), 0.0f), 255.0f) + 0.5f);
		lpPixel[1] = (vlByte)(std::min(std::max((sY + 1.0f) * (255.0f / 2.0f), 0.0f), 255.0f) + 0.5f);
		lpPixel[2] = (vlByte)(std::min(std::max((sZ + 1.0f) * (255.0f / 2.0f), 0.0f), 255.0f) + 0.5f);
	}
}

//
// NormalizeRGBA32F()
//
vlVoid CVTFFile::NormalizeRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight)
{
	vlSingle *lpLast = lpImageDataRGBA32F + ((size_t)uiWidth * (size_t)uiHeight * 4);

	for(vlSingle *lpPixel = lpImageDataRGBA32F; lpPixel < lpLast; lpPixel += 4)
	{
		vlSingle sLength = sqrtf(lpPixel[0] * lpPixel[0] + lpPixel[1] * lpPixel[1] + lpPixel[2] * lpPixel[2]);

		if(sLength < 0.00001f)
		{
			// degenerate normal
			lpPixel[0] = 0.0f;
			lpPixel[1] = 0.0f;
			lpPixel[2] = 1.0f;
		}
		else
		{
			lpPixel[0] /= sLength;
			lpPixel[1] /= sLength;
			lpPixel[2] /= sLength;
		}
	}
}

//
// ResizeRGBA32F()
// Re-size 32 bit float image data.
//
vlBool CVTFFile::ResizeRGBA32F(vlSingle *lpSource, vlSingle *lpDest, vlUInt uiSourceWidth, vlUInt uiSourceHeight, vlUInt uiDestWidth, vlUInt uiDestHeight, VTFMipmapFilter ResizeFilter, Diagnostics::CError *pError)
{
	Diagnostics::CError ErrorDiscard;
	Diagnostics::CError &Error = pError ? *pError : ErrorDiscard;
	assert(ResizeFilter >= 0 && ResizeFilter < MIPMAP_FILTER_COUNT);

	if(!stbir_resize_float_generic(
		lpSource, (int)uiSourceWidth, (int)uiSourceHeight, 0,
		lpDest, (int)uiDestWidth, (int)uiDestHeight, 0,
		4, 3, STBIR_FLAG_ALPHA_PREMULTIPLIED, STBIR_EDGE_CLAMP, GetSTBFilter(ResizeFilter), STBIR_COLORSPACE_LINEAR, NULL))
	{
		Error.Set("Error resizing image.");
		return vlFalse;
	}

	return vlTrue;
}

//
// CorrectImageGamma()
// Do gamma correction on the image data.
//
vlVoid CVTFFile::CorrectImageGamma(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight, vlSingle sGammaCorrection)
{
	if(sGammaCorrection == 1.0f)
	{
		return;
	}

	vlByte bTable[256];

	sGammaCorrection = 1.0f / sGammaCorrection;

	// Precalculate all possible gamma correction values.
	for(vlUInt i = 0; i < 256; i++)
	{
		bTable[i] = (vlByte)(pow((vlSingle)i / 255.0f, sGammaCorrection) * 255.0f);
	}

	vlByte *lpImageDataRGBA8888End = lpImageDataRGBA8888 + uiWidth * uiHeight * 4;

	// Do gamma correction on RGB channels.
	for(; lpImageDataRGBA8888 < lpImageDataRGBA8888End; lpImageDataRGBA8888 += 4)
	{
		lpImageDataRGBA8888[0] = bTable[lpImageDataRGBA8888[0]];
		lpImageDataRGBA8888[1] = bTable[lpImageDataRGBA8888[1]];
		lpImageDataRGBA8888[2] = bTable[lpImageDataRGBA8888[2]];
	}
}

//
// CorrectImageGammaRGBA32F()
// Do gamma correction on 32 bit float image data.
//
vlVoid CVTFFile::CorrectImageGammaRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight, vlSingle sGammaCorrection)
{
	if(sGammaCorrection == 1.0f)
	{
		return;
	}

	sGammaCorrection = 1.0f / sGammaCorrection;

	vlSingle *lpImageDataRGBA32FEnd = lpImageDataRGBA32F + uiWidth * uiHeight * 4;

	// Do gamma correction on RGB channels.
	for(; lpImageDataRGBA32F < lpImageDataRGBA32FEnd; lpImageDataRGBA32F += 4)
	{
		for(vlUInt i = 0; i < 3; i++)
		{
			if(lpImageDataRGBA32F[i] > 0.0f)
			{
				lpImageDataRGBA32F[i] = (vlSingle)pow(lpImageDataRGBA32F[i], sGammaCorrection);
			}
		}
	}
}

//
// ComputeImageReflectivity()
// Compute the image data reflectivity value.
//
vlVoid CVTFFile::ComputeImageReflectivity(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight, vlSingle &sX, vlSingle &sY, vlSingle &sZ)
{
	sX = sY = sZ = 0.0f;

	vlSingle sTable[256];

	//
	// Precalculate all possible reflectivity values.
	//

	for(vlUInt i = 0; i < 256; i++)
	{
		sTable[i] = (vlSingle)pow((vlSingle)i / 255.0f, 2.2f);
	}

	//
	// Compute reflectivity on RGB channels.
	//

	// This is the method Valve uses.

	/*vlByte *lpImageDataRGBA8888End = lpImageDataRGBA8888 + uiWidth * uiHeight * 4;

	for(; lpImageDataRGBA8888 < lpImageDataRGBA8888End; lpImageDataRGBA8888 += 4)
	{
		sX += sTable[lpImageDataRGBA8888[0]];
		sY += sTable[lpImageDataRGBA8888[1]];
		sZ += sTable[lpImageDataRGBA8888[2]];
	}

	vlSingle sInverse = 1.0f / (vlSingle)(uiWidth * uiHeight);

	sX *= sInverse;
	sY *= sInverse;
	sZ *= sInverse;*/

	// This method is better on floating point limitations for large images then the above.

	vlSingle sTempX, sTempY, sTempZ, sInverse;

	for(vlUInt j = 0; j < uiHeight; j++)
	{
		sTempX = sTempY = sTempZ = 0.0f;

		for(vlUInt i = 0; i < uiWidth; i++)
		{
			vlUInt uiIndex = (i + j * uiWidth) * 4;

			sTempX += sTable[lpImageDataRGBA8888[uiIndex + 0]];
			sTempY += sTable[lpImageDataRGBA8888[uiIndex + 1]];
			sTempZ += sTable[lpImageDataRGBA8888[uiIndex + 2]];
		}

		sInverse = 1.0f / (vlSingle)uiWidth;

		sX += sTempX * sInverse;
		sY += sTempY * sInverse;
		sZ += sTempZ * sInverse;
	}

	sInverse = 1.0f / (vlSingle)uiHeight;

	sX *= sInverse;
	sY *= sInverse;
	sZ *= sInverse;
}

//
// ComputeImageReflectivityRGBA32F()
// Compute the reflectivity value of 32 bit float image data.
//
vlVoid CVTFFile::ComputeImageReflectivityRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight, vlSingle &sX, vlSingle &sY, vlSingle &sZ)
{
	sX = sY = sZ = 0.0f;

	vlSingle sTempX, sTempY, sTempZ, sInverse;

	for(vlUInt j = 0; j < uiHeight; j++)
	{
		sTempX = sTempY = sTempZ = 0.0f;

		for(vlUInt i = 0; i < uiWidth; i++)
		{
			vlUInt uiIndex = (i + j * uiWidth) * 4;

			sTempX += std::min(std::max(lpImageDataRGBA32F[uiIndex + 0], 0.0f), 1.0f);
			sTempY += std::min(std::max(lpImageDataRGBA32F[uiIndex + 1], 0.0f), 1.0f);
			sTempZ += std::min(std::max(lpImageDataRGBA32F[uiIndex + 2], 0.0f), 1.0f);
		}

		sInverse = 1.0f / (vlSingle)uiWidth;

		sX += sTempX * sInverse;
		sY += sTempY * sInverse;
		sZ += sTempZ * sInverse;
	}

	sInverse = 1.0f / (vlSingle)uiHeight;

	sX *= sInverse;
	sY *= sInverse;
	sZ *= sInverse;
}

//
// FlipImage()
// Flips image data over the X axis.
//
vlVoid CVTFFile::FlipImage(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	vlUInt *lpImageData = (vlUInt *)lpImageDataRGBA8888;

	for(vlUInt i = 0; i < uiWidth; i++)
	{
		for(vlUInt j = 0; j < uiHeight / 2; j++)
		{
			vlUInt *pOne = lpImageData + (i + j * uiWidth);
			vlUInt *pTwo = lpImageData + (i + (uiHeight - j - 1) * uiWidth);

			vlUInt uiTemp = *pOne;
			*pOne = *pTwo;
			*pTwo = uiTemp;
		}
	}
}

//
// FlipImageRGBA32F()
// Flips 32 bit float image data over the X axis.
//
vlVoid CVTFFile::FlipImageRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight)
{
	for(vlUInt i = 0; i < uiWidth; i++)
	{
		for(vlUInt j = 0; j < uiHeight / 2; j++)
		{
			vlSingle *pOne = lpImageDataRGBA32F + (i + j * uiWidth) * 4;
			vlSingle *pTwo = lpImageDataRGBA32F + (i + (uiHeight - j - 1) * uiWidth) * 4;

			for(vlUInt k = 0; k < 4; k++)
			{
				vlSingle sTemp = pOne[k];
				pOne[k] = pTwo[k];
				pTwo[k] = sTemp;
			}
		}
	}
}

//
// MirrorImage()
// Flips image data over the Y axis.
//
vlVoid CVTFFile::MirrorImage(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	vlUInt *lpImageData = (vlUInt *)lpImageDataRGBA8888;

	for(vlUInt i = 0; i < uiWidth / 2; i++)
	{
		for(vlUInt j = 0; j < uiHeight; j++)
		{
			vlUInt *pOne = lpImageData + (i + j * uiWidth);
			vlUInt *pTwo = lpImageData + ((uiWidth - i - 1) + j * uiWidth);

			vlUInt uiTemp = *pOne;
			*pOne = *pTwo;
			*pTwo = uiTemp;
		}
	}
}

template <typename T>
static void DilateImage(T *lpData, vlUInt uiWidth, vlUInt uiHeight)
{
	const size_t uiCount = static_cast<size_t>(uiWidth) * uiHeight;

	std::vector<vlByte> vFilled(uiCount);
	bool bAnyFilled = false, bAnyEmpty = false;
	for(size_t i = 0; i < uiCount; i++)
	{
		vFilled[i] = lpData[i * 4 + 3] > T(0) ? 1 : 0;
		bAnyFilled = bAnyFilled || vFilled[i];
		bAnyEmpty = bAnyEmpty || !vFilled[i];
	}

	if(!bAnyFilled || !bAnyEmpty)
	{
		return;
	}

	const auto forNeighbours = [uiWidth, uiHeight](size_t i, auto &&Func)
	{
	    int x = static_cast<int>(i % uiWidth), y = static_cast<int>(i / uiWidth);
		for(int dy = -1; dy <= 1; dy++)
		{
			for(int dx = -1; dx <= 1; dx++)
			{
				int nx = x + dx, ny = y + dy;
				if((dx != 0 || dy != 0) && nx >= 0 && ny >= 0
					&& nx < static_cast<int>(uiWidth) && ny < static_cast<int>(uiHeight))
				{
					Func(static_cast<size_t>(ny) * uiWidth + nx);
				}
			}
		}
	};

	std::vector<size_t> vFrontier;
	for(size_t i = 0; i < uiCount; i++)
	{
		if(vFilled[i] != 1)
		{
			continue;
		}
		forNeighbours(i, [&](size_t n)
		{
			if(vFilled[n] == 0)
			{
				vFilled[n] = 2;
				vFrontier.push_back(n);
			}
		});
	}

	std::vector<size_t> vNext;
	while(!vFrontier.empty())
	{
		for(size_t i : vFrontier)
		{
			double dSum[3] = { 0.0, 0.0, 0.0 };
			int iSamples = 0;
			forNeighbours(i, [&](size_t n)
			{
				if(vFilled[n] == 1)
				{
					for(int c = 0; c < 3; c++)
						dSum[c] += lpData[n * 4 + c];
					iSamples++;
				}
			});

			for(int c = 0; c < 3; c++)
			{
				double dValue = dSum[c] / iSamples;
				lpData[i * 4 + c] = std::is_floating_point<T>::value
					? static_cast<T>(dValue) : static_cast<T>(dValue + 0.5);
			}
		}

		vNext.clear();
		for(size_t i : vFrontier)
		{
			vFilled[i] = 1;
		}

		for(size_t i : vFrontier)
		{
			forNeighbours(i, [&](size_t n)
			{
				if(vFilled[n] == 0)
				{
					vFilled[n] = 2;
					vNext.push_back(n);
				}
			});
		}
		vFrontier.swap(vNext);
	}
}

vlVoid CVTFFile::Dilate(vlByte *lpImageDataRGBA8888, vlUInt uiWidth, vlUInt uiHeight)
{
	if(lpImageDataRGBA8888 != 0)
		DilateImage(lpImageDataRGBA8888, uiWidth, uiHeight);
}

vlVoid CVTFFile::DilateRGBA32F(vlSingle *lpImageDataRGBA32F, vlUInt uiWidth, vlUInt uiHeight)
{
	if(lpImageDataRGBA32F != 0)
		DilateImage(lpImageDataRGBA32F, uiWidth, uiHeight);
}
