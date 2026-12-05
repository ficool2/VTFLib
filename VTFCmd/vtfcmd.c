/*
 * VTFCmd
 * Copyright (C) 2005-2010 Neil Jedrzejewski & Ryan Gregg
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 */

#include "stdafx.h"
#include "enumerations.h"
#include "platform.h"

#include <ctype.h>

#define MAX_ITEMS	1024

vlUInt uiFileCount = 0;
vlChar *lpFiles[MAX_ITEMS];							// Files to convert.
vlUInt uiFolderCount = 0;
vlChar *lpFolders[MAX_ITEMS];						// Folders to convert.
vlBool bRecursive = vlFalse;						// Recursively search folders.

vlUInt uiProcessed = 0;								// Files processed.
vlUInt uiCompleted = 0;								// Files processed without error.

vlChar *lpPrefix = "";								// String to add to start of output file name.
vlChar *lpPostfix = "";								// String to add to end of output file name.
vlChar *lpOutput = 0;								// Output folder.

vlBool bSilent = vlFalse;							// Don't display output.
vlBool bPause = vlFalse;							// Don't pause the console.
vlBool bHelp = vlFalse;								// Display help.

VLImage *pVTFImage = 0;								// VTF image handle.
VLMaterial *pVMTMaterial = 0;						// VMT material handle.
ILuint uiDevILImage;								// DevIL image handle.

VTFImageFormat AlphaFormat = IMAGE_FORMAT_DXT5;		// VTF image format for alpha textures.
VTFImageFormat NormalFormat = IMAGE_FORMAT_DXT1;	// VTF image format for non-alpha textures.
SVTFCreateOptions CreateOptions;					// VTF creation options.
vlChar *lpShader = 0;								// VMT shader to use.
vlUInt uiParameterCount = 0;
vlChar *lpParameters[MAX_ITEMS][2];					// VMT parameters.
vlChar *lpExportFormat = "tga";						// Format extension for exporting VTF images.

vlBool bDistanceAlpha = vlFalse;					// Encode the alpha channel as a distance field.
vlSingle sDistanceAlphaSpread = 1.0f;				// Width of the distance field gradient in output pixels.
vlUInt uiDistanceAlphaReduce = 1;					// Amount to shrink the image by after computing the field.
vlByte bDistanceAlphaThreshold = 10;				// Source alpha above which a pixel is inside the shape.
vlUInt uiKeepMipmaps = 0;							// Mipmap levels to keep when stripping .vtf files
vlBool bDilate = vlFalse;							// Bleed opaque colours into fully transparent pixels.
vlUInt uiPad = 0;									// Transparent border to add around each image.
vlBool bAnimate = vlFalse;							// Combine all input images into one animated texture.
vlUInt uiFrameCount = 0;
vlChar *lpFrames[MAX_ITEMS];						// Image files queued as animation frames.

void Pause();
void Print(const vlChar *lpFormat, ...);
void PrintUsage(const vlChar *lpError, ...);

void ProcessFile(vlChar *lpInputFile);
void ProcessFolder(vlChar *lpInputFolder, vlChar *lpWildcard);
void ProcessAnimation();

//
// stristr()
// Case insensitive version of strstr().
//
char *stristr(const char *string, const char *strSearch)
{
	const char *ptr = string;
	const char *ptr2;

    while(1)
	{
		ptr = strchr(string, toupper(*strSearch));
		ptr2 = strchr(string, tolower(*strSearch));

		if(ptr == 0)
		{
			ptr = ptr2;
		}
		if(ptr == 0)
		{
			break;
		}
		if(ptr2 && (ptr2 < ptr))
		{
			ptr = ptr2;
		}
		if(!strnicmp(ptr, strSearch, strlen(strSearch)))
		{
			return (char *)ptr;
		}

		string = ptr + 1;
    }

    return 0;
}

//
// strrpl()
// Replace a char in a string with another.
//
void strrpl(char *string, char chr, char rplChr)
{
	while(*string != 0)
	{
		if(*string == chr)
			*string = rplChr;
		string++;
	}
}

int main(int argc, char* argv[])
{
	int i;
	vlChar *lpWildcard;					// Holds wildcard string for folder searches.

	VTFImageFormat ImageFormat;			// Temp variable for string to VTFImageFormat test.
	VTFImageFlag ImageFlag;				// Temp variable for string to VTFImageFlag test.

	vlUInt uiTemp0, uiTemp1;			// Temp variables for string to integer test.
	vlInt iTemp0;						// Temp variable for signed string to integer test.
	vlSingle sTemp;						// Temp variable for string to single test.

	VTFResizeMethod ResizeMethod;		// Temp variable for string to VTFResizeMethod test.

	VTFMipmapFilter MipmapFilter;		// Temp variable for string to VTFMipmapFilter test.

	vlBool bDirectory;

	// Check we have the right DLL version.
	if(vlGetVersion() != VL_VERSION)
	{
		Print("Wrong VTFLib version.\n");
		return 1;
	}

	// Fill in our CreateOptions struct with VTFLib defaults.
	vlImageCreateDefaultCreateStructure(&CreateOptions);

	// Grab command arguments.
	switch(argc)
	{
	case 1:
		// If no arguments assume double click.
		bPause = vlTrue;
		break;
	case 2:
		// If only one argument assume drag and drop.
		if(PathInfo(argv[1], &bDirectory))
		{
			if(bDirectory)
			{
				lpFolders[uiFolderCount++] = argv[1];
				CreateOptions.bResize = vlTrue;
				bPause = vlTrue;
			}
			else
			{
				lpFiles[uiFileCount++] = argv[1];
				CreateOptions.bResize = vlTrue;
				bPause = vlTrue;
			}

			break;
		}
		// Fall through.
	default:
		for(i = 1; i < argc; i++)
		{
			if(stricmp(argv[i], "-file") == 0)
			{
				if(i + 1 < argc && uiFileCount < MAX_ITEMS)
				{
					lpFiles[uiFileCount++] = argv[++i];
				}
				else
				{
					PrintUsage("-file expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-folder") == 0)
			{
				if(i + 1 < argc && uiFolderCount < MAX_ITEMS)
				{
					lpFolders[uiFolderCount++] = argv[++i];
				}
				else
				{
					PrintUsage("-folder expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-output") == 0)
			{
				if(i + 1 < argc)
				{
					lpOutput = argv[++i];
				}
				else
				{
					PrintUsage("-output expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-prefix") == 0)
			{
				if(i + 1 < argc)
				{
					lpPrefix = argv[++i];
				}
				else
				{
					PrintUsage("-prefix expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-postfix") == 0)
			{
				if(i + 1 < argc)
				{
					lpPostfix = argv[++i];
				}
				else
				{
					PrintUsage("-postfix expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-version") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u.%u", &uiTemp0, &uiTemp1) == 2)
				{
					CreateOptions.uiVersion[0] = uiTemp0;
					CreateOptions.uiVersion[1] = uiTemp1;
				}
				else
				{
					PrintUsage("-version expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-compress") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%d", &iTemp0) == 1
					&& iTemp0 >= VTF_AUX_COMPRESSION_LEVEL_DEFAULT && iTemp0 <= VTF_AUX_COMPRESSION_LEVEL_MAX)
				{
					CreateOptions.sAuxCompressionLevel = (vlShort)iTemp0;
				}
				else
				{
					PrintUsage("-compress expects an integer argument between %d and %d.", 
						VTF_AUX_COMPRESSION_LEVEL_DEFAULT, VTF_AUX_COMPRESSION_LEVEL_MAX);
					return 2;
				}
			}
			else if(stricmp(argv[i], "-cmethod") == 0)
			{
				if(i + 1 < argc)
				{
					i++;
					if(stricmp(argv[i], "deflate") == 0)
					{
						CreateOptions.sAuxCompressionMethod = AUX_COMPRESSION_METHOD_DEFLATE;
					}
					else if(stricmp(argv[i], "zstd") == 0)
					{
						CreateOptions.sAuxCompressionMethod = AUX_COMPRESSION_METHOD_ZSTD;
					}
					else
					{
						PrintUsage("Unknown compression method: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-cmethod expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-format") == 0)
			{
				if(i + 1 < argc)
				{
					ImageFormat = StringToImageFormat(argv[++i]);
					if(ImageFormat != IMAGE_FORMAT_COUNT)
					{
						NormalFormat = ImageFormat;
					}
					else
					{
						PrintUsage("Unknown format: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-format expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-srgb") == 0)
			{
				CreateOptions.bSRGB = vlTrue;
				CreateOptions.uiFlags |= TEXTUREFLAGS_SRGB;
			}
			else if(stricmp(argv[i], "-normal") == 0)
			{
				CreateOptions.bNormalMap = vlTrue;
				CreateOptions.uiFlags |= TEXTUREFLAGS_NORMAL;
			}
			else if(stricmp(argv[i], "-alphaformat") == 0)
			{
				if(i + 1 < argc)
				{
					ImageFormat = StringToImageFormat(argv[++i]);
					if(ImageFormat != IMAGE_FORMAT_COUNT)
					{
						AlphaFormat = ImageFormat;
					}
					else
					{
						PrintUsage("Unknown format: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-format expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-exportformat") == 0)
			{
				if(i + 1 < argc)
				{
					lpExportFormat = argv[++i];
				}
				else
				{
					PrintUsage("-exportformat expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-flag") == 0)
			{
				if(i + 1 < argc)
				{
					ImageFlag = StringToImageFlag(argv[++i]);
					if(ImageFlag != TEXTUREFLAGS_COUNT)
					{
						CreateOptions.uiFlags |= ImageFlag;
					}
					else
					{
						PrintUsage("Unknown flag: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-flag expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-resize") == 0)
			{
				CreateOptions.bResize = vlTrue;
			}
			else if(stricmp(argv[i], "-rmethod") == 0)
			{
				if(i + 1 < argc)
				{
					ResizeMethod = StringToResizeMethod(argv[++i]);
					if(ResizeMethod != RESIZE_COUNT)
					{
						CreateOptions.ResizeMethod = ResizeMethod;
					}
					else
					{
						PrintUsage("Unknown rmethod: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-rmethod expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-rfilter") == 0)
			{
				if(i + 1 < argc)
				{
					MipmapFilter = StringToMipmapFilter(argv[++i]);
					if(MipmapFilter != MIPMAP_FILTER_COUNT)
					{
						CreateOptions.ResizeFilter = MipmapFilter;
					}
					else
					{
						PrintUsage("Unknown rfilter: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-rfilter expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-rwidth") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1)
				{
					CreateOptions.uiResizeWidth = uiTemp0;
					if(CreateOptions.uiResizeWidth != 0 && CreateOptions.uiResizeHeight != 0)
					{
						CreateOptions.ResizeMethod = RESIZE_SET;
					}
				}
				else
				{
					PrintUsage("-rwidth expects unsigned integer argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-rheight") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1)
				{
					CreateOptions.uiResizeHeight = uiTemp0;
					if(CreateOptions.uiResizeWidth != 0 && CreateOptions.uiResizeHeight != 0)
					{
						CreateOptions.ResizeMethod = RESIZE_SET;
					}
				}
				else
				{
					PrintUsage("-rheight expects unsigned integer argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-rclampwidth") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1)
				{
					CreateOptions.uiResizeClampWidth = uiTemp0;
				}
				else
				{
					PrintUsage("-rclampwidth expects unsigned integer argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-rclampheight") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1)
				{
					CreateOptions.uiResizeClampHeight = uiTemp0;
				}
				else
				{
					PrintUsage("-rclampheight expects unsigned integer argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-rkeepaspect") == 0)
			{
				CreateOptions.bResizeClampAspect = vlTrue;
			}
			else if(stricmp(argv[i], "-gamma") == 0)
			{
				CreateOptions.bGammaCorrection = vlTrue;
			}
			else if(stricmp(argv[i], "-gcorrection") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%f", &sTemp) == 1)
				{
					CreateOptions.sGammaCorrection = sTemp;
				}
				else
				{
					PrintUsage("-gcorrection expects single argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-distancealpha") == 0)
			{
				bDistanceAlpha = vlTrue;
			}
			else if(stricmp(argv[i], "-dspread") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%f", &sTemp) == 1 && sTemp > 0.0f)
				{
					sDistanceAlphaSpread = sTemp;
				}
				else
				{
					PrintUsage("-dspread expects a positive single argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-dreduce") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1 && uiTemp0 >= 1)
				{
					uiDistanceAlphaReduce = uiTemp0;
				}
				else
				{
					PrintUsage("-dreduce expects an unsigned integer argument of 1 or more.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-dthreshold") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1 && uiTemp0 <= 255)
				{
					bDistanceAlphaThreshold = (vlByte)uiTemp0;
				}
				else
				{
					PrintUsage("-dthreshold expects an unsigned integer argument between 0 and 255.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-dilate") == 0)
			{
				bDilate = vlTrue;
			}
			else if(stricmp(argv[i], "-pad") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1)
				{
					uiPad = uiTemp0;
				}
				else
				{
					PrintUsage("-pad expects an unsigned integer argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-animate") == 0)
			{
				bAnimate = vlTrue;
			}
			else if(stricmp(argv[i], "-nomipmaps") == 0)
			{
				CreateOptions.bMipmaps = vlFalse;
			}
			else if(stricmp(argv[i], "-stripmips") == 0)
			{
				uiKeepMipmaps = 1;
			}
			else if(stricmp(argv[i], "-keepmips") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%u", &uiTemp0) == 1 && uiTemp0 > 0)
				{
					uiKeepMipmaps = uiTemp0;
				}
				else
				{
					PrintUsage("-keepmips expects a positive integer argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-mfilter") == 0)
			{
				if(i + 1 < argc)
				{
					MipmapFilter = StringToMipmapFilter(argv[++i]);
					if(MipmapFilter != MIPMAP_FILTER_COUNT)
					{
						CreateOptions.MipmapFilter = MipmapFilter;
					}
					else
					{
						PrintUsage("Unknown mfilter: %s.", argv[i]);
						return 2;
					}
				}
				else
				{
					PrintUsage("-mfilter expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-bumpscale") == 0)
			{
				if(i + 1 < argc && sscanf(argv[++i], "%f", &sTemp) == 1)
				{
					CreateOptions.sBumpScale = sTemp;
				}
				else
				{
					PrintUsage("-bumpscale expects single argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-nothumbnail") == 0)
			{
				CreateOptions.bThumbnail = vlFalse;
			}
			else if(stricmp(argv[i], "-noreflectivity") == 0)
			{
				CreateOptions.bReflectivity = vlFalse;
			}
			else if(stricmp(argv[i], "-shader") == 0)
			{
				if(i + 1 < argc)
				{
					lpShader = argv[++i];
				}
				else
				{
					PrintUsage("-shader expects string argument.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-param") == 0)
			{
				if(i + 2 < argc)
				{
					lpParameters[uiParameterCount][0] = argv[++i];
					lpParameters[uiParameterCount][1] = argv[++i];

					uiParameterCount++;
				}
				else
				{
					PrintUsage("-shader expects two string arguments.");
					return 2;
				}
			}
			else if(stricmp(argv[i], "-recurse") == 0)
			{
				bRecursive = vlTrue;
			}
			else if(stricmp(argv[i], "-silent") == 0)
			{
				bSilent = vlTrue;
			}
			else if(stricmp(argv[i], "-pause") == 0)
			{
				bPause = vlTrue;
			}
			else if(stricmp(argv[i], "-help") == 0)
			{
				bHelp = vlTrue;
			}
			else
			{
				PrintUsage("Unknown argument: %s.", argv[i]);
				return 2;
			}
		}
		break;
	}

	// If the user just wants help, give it to them.
	if(bHelp)
	{
		PrintUsage(0);
		return 0;
	}

	// Make sure we have something to do.
	if(uiFileCount == 0 && uiFolderCount == 0)
	{
		PrintUsage("-file or -folder not specified.");
		return 2;
	}

	// Create the VTFLib handles.
	pVTFImage = vlCreateImage();
	pVMTMaterial = vlCreateMaterial();

	if(pVTFImage == 0 || pVMTMaterial == 0)
	{
		Print("Error: out of memory.\n");
		vlDeleteMaterial(pVMTMaterial);
		vlDeleteImage(pVTFImage);
		return 1;
	}

	// Initialize DevIL.
	ilInit();

	ilEnable(IL_ORIGIN_SET);  // Filps images that are upside down (by format).
	ilOriginFunc(IL_ORIGIN_UPPER_LEFT);

	ilGenImages(1, &uiDevILImage);
	ilBindImage(uiDevILImage);

	// Process files.
	for(i = 0; i < (int)uiFileCount; i++)
	{
		ProcessFile(lpFiles[i]);
	}

	// Process folders.
	for(i = 0; i < (int)uiFolderCount; i++)
	{
		// Grab the wildcard string from the folder path.
		if((lpWildcard = strrchr(lpFolders[i], PATH_SEPARATOR)) == 0)
		{
			lpWildcard = DEFAULT_WILDCARD;
		}
		else
		{
			// Wildcard starts after last path separator.  e.g. C:\input\*.bmp
			*lpWildcard = '\0';
			lpWildcard++;

			// If there is no wildcard after the last separator, use the default.
			if(*lpWildcard == '\0')
			{
				lpWildcard = DEFAULT_WILDCARD;
			}
		}

		ProcessFolder(lpFolders[i], lpWildcard);
	}

	if(bAnimate)
	{
		ProcessAnimation();
	}

	// Shutdown DevIL.
	ilDeleteImages(1, &uiDevILImage);

	ilShutDown();

	// Free the VTFLib handles.
	vlDeleteMaterial(pVMTMaterial);
	pVMTMaterial = 0;

	vlDeleteImage(pVTFImage);
	pVTFImage = 0;

	Print("%d/%d files completed.\n", uiCompleted, uiProcessed);

	// Pause the console.
	Pause();

	return 0;
}

//
// Pause()
// Puase the console.
//
void Pause()
{
	if(bPause)
	{
		Print("Press any key to continue...");
		getchar();
	}
}

//
// Print()
// Wrap printf() so we don't have to keep checking for silent mode.
//
void Print(const vlChar *lpFormat, ...)
{
	va_list ArgumentList;

	if(!bSilent)
	{
		va_start(ArgumentList, lpFormat);
		vprintf(lpFormat, ArgumentList);
		va_end(ArgumentList);
	}
}

//
// PrintUsage()
// Print VTFCmd command line usage help string.
//
void PrintUsage(const vlChar *lpError, ...)
{
	va_list ArgumentList;

	Print("Correct vtfcmd usage:\n");
	Print(" -file <path>             (Input file path.)\n");
	Print(" -folder <path>           (Input directory search string.)\n");
	Print(" -output <path>           (Output directory.)\n");
	Print(" -prefix <string>         (Output file prefix.)\n");
	Print(" -postfix <string>        (Output file postfix.)\n");
	Print(" -version <string>        (Output version.)\n");
	Print(" -format <string>         (Output format to use on non-alpha (colour) textures.)\n");
	Print(" -compress <integer>      (Compress image data; -1 default, 0 off, 1-9. Requires version 7.6.)\n");
	Print(" -cmethod <string>        (Compression method: deflate or zstd.)\n");
	Print(" -alphaformat <string>    (Output format to use on alpha textures.)\n");
	Print(" -srgb                    (Whether to treat image as sRGB colour space or not)\n");
	Print(" -normal                  (Treat image as a normal map; re-normalizes resized images and mipmaps.)\n");
	Print(" -flag <string>           (Output flags to set.)\n");
	Print(" -resize                  (Resize the input to a power of 2.)\n");
	Print(" -rmethod <string>        (Resize method to use.)\n");
	Print(" -rfilter <string>        (Resize filter to use.)\n");
	Print(" -rwidth <integer>        (Resize to specific width.)\n");
	Print(" -rheight <integer>       (Resize to specific height.)\n");
	Print(" -rclampwidth <integer>   (Maximum width to resize to.)\n");
	Print(" -rclampheight <integer>  (Maximum height to resize to.)\n");
	Print(" -rkeepaspect             (Preserve aspect ratio when clamping; scales both dimensions.)\n");
	Print(" -gamma                   (Gamma correct image.)\n");
	Print(" -gcorrection <single>    (Gamma correction to use.)\n");
	Print(" -distancealpha           (Encode the alpha channel as a distance field.)\n");
	Print(" -dspread <single>        (Width of the distance field gradient in output pixels.)\n");
	Print(" -dreduce <integer>       (Shrink the image by this factor after computing the field.)\n");
	Print(" -dthreshold <integer>    (Source alpha above which a pixel is inside the shape.)\n");
	Print(" -dilate                  (Bleed edge colours into fully transparent pixels.)\n");
	Print(" -pad <integer>           (Add this many transparent pixels around each edge.)\n");
	Print(" -animate                 (Combine all input images into one animated texture.)\n");
	Print(" -nomipmaps               (Don't generate mipmaps.)\n");
	Print(" -mfilter <string>        (Mipmap filter to use.)\n");
	Print(" -stripmips               (Strip all mipmaps, same as -keepmips 1.)\n");
	Print(" -keepmips <integer>      (Strip down to this many mipmaps.)\n");
	Print(" -bumpscale <single>      (Engine bump mapping scale to use.)\n");
	Print(" -nothumbnail             (Don't generate thumbnail image.)\n");
	Print(" -noreflectivity          (Don't calculate reflectivity.)\n");
	Print(" -shader <string>         (Create a material for the texture.)\n");
	Print(" -param <string> <string> (Add a parameter to the material.)\n");
	Print(" -recurse                 (Process directories recursively.)\n");
	Print(" -exportformat <string>   (Convert VTF files to the format of this extension.)\n");
	Print(" -silent                  (Silent mode.)\n");
	Print(" -pause                   (Pause when done.)\n");
	Print(" -help                    (Display vtfcmd help.)\n");
	Print("\n");
	Print("Example vtfcmd usage:\n");
	Print("vtfcmd.exe -file \"C:\\texture1.bmp\" -file \"C:\\texture2.bmp\" -format \"dxt1\"\n");
	Print("vtfcmd.exe -folder \"C:\\input\\*.tga\" -output \"C:\\output\" -recurse -pause\n");
	Print("vtfcmd.exe -folder \"C:\\output\\*.vtf\" -output \"C:\\input\" -exportformat \"jpg\"\n");
	Print("vtfcmd.exe -folder \"C:\\textures\\*.vtf\" -stripmips\n");
	Print("vtfcmd.exe -folder \"C:\\frames\\*.png\" -animate -dilate -format bc7 -alphaformat bc7 -version 7.6 -nomipmaps\n");

	if(lpError != 0 && !bSilent)
	{
		Print("\n");
		Print("Error:\n");

		va_start(ArgumentList, lpError);
		vprintf(lpError, ArgumentList);
		va_end(ArgumentList);

		Print("\n");
	}

	if(bHelp)
	{
		Print("\n");
		Print("Formats: RGBA8888, ABGR8888, RGB888, BGR888, RGB565, I8, IA88, A8,\n");
		Print("         RGB888_BLUESCREEN, BGR888_BLUESCREEN, ARGB8888, BGRA8888, DXT1,\n");
		Print("         DXT3, DXT5, BGRX8888, BGR565, BGRX5551, BGRA4444,DXT1_ONEBITALPHA,\n");
		Print("         BGRA5551, UV88, UVWQ8888, RGBA16161616F, RGBA16161616, UVLX8888,\n");
		Print("         BC7, BC6H, BC6H_UNSIGNED, RGBA32323232F, RGB323232F, R32F\n");

		Print("\n");
		Print("Flags:   POINTSAMPLE, TRILINEAR, CLAMPS, CLAMPT, ANISOTROPIC, HINT_DXT5,\n");
		Print("         NORMAL, NOMIP, NOLOD, MINMIP, PROCEDURAL, RENDERTARGET,\n");
		Print("         DEPTHRENDERTARGET, NODEBUGOVERRIDE, SINGLECOPY, NODEPTHBUFFER\n");
		Print("         CLAMPU, VERTEXTEXTURE, SSBUMP, BORDER");

		Print("\n");
		Print("Resize Method:  NEAREST, BIGGEST, SMALLEST, NEAREST4, BIGGEST4, SMALLEST4\n");

		Print("\n");
		Print("Resize Filter:  POINT, BOX, TRIANGLE, QUADRATIC, CUBIC, CATROM, MITCHELL\n");
		Print("                GAUSSIAN, SINC, BESSEL, HANNING, HAMMING, BLACKMAN, KAISER, NICE\n");

		Print("\n");
		Print("Normal Kernal:  4X, 3X3, 5X5, 7X7, 9X9, DUDV\n");

		Print("\n");
		Print("Normal Height:  ALPHA, AVERAGERGB, BIASEDRGB, RED, GREEN, BLUE, MAXRGB,\n");
		Print("                COLORSPACE\n");

		Print("\n");
		Print("Normal Alpha:   NOCHANGE, HEIGHT, BLACK, WHITE\n");
	}

	Pause();
}

//
// CreateOutputPath()
// Create an output file path from the input file path.
//
void CreateOutputPath(vlChar *lpOutputFile, vlChar *lpInputFile, vlChar *lpExtension)
{
	vlChar *lpTemp;

	// Create output file string.
	if(lpOutput != 0 && *lpOutput != '\0')
	{
		// Put the file in the lpOutput directory.
		sprintf(lpOutputFile, "%s" PATH_SEPARATOR_STRING, lpOutput);
	}
	else
	{
		// Put the file in the same directory as the input file.
		strcpy(lpOutputFile, lpInputFile);
		if((lpTemp = strrchr(lpOutputFile, PATH_SEPARATOR)) != 0)
		{
			*(lpTemp + 1) = '\0';
		}
		else
		{
			*lpOutputFile = '\0';
		}
	}

	// Add the prefix to the file name.
	strcat(lpOutputFile, lpPrefix);

	// Add the file name of the input file to the file name.
	if((lpTemp = strrchr(lpInputFile, PATH_SEPARATOR)) != 0)
	{
		strcat(lpOutputFile, lpTemp + 1);
	}
	else
	{
		strcat(lpOutputFile, lpInputFile);
	}

	if((lpTemp = strrchr(lpOutputFile, '.')) != 0 && lpTemp > strrchr(lpOutputFile, PATH_SEPARATOR))
	{
		*lpTemp = '\0';
	}

	// Add the postfix to the file name.
	strcat(lpOutputFile, lpPostfix);

	// Add the extension to the file name.
	strcat(lpOutputFile, ".");
	strcat(lpOutputFile, lpExtension);
}

//
// FlipImage()
// Flip lpImageData over the horizontal axis.
//
void FlipImage(vlByte *lpImageData, vlUInt uiWidth, vlUInt uiHeight, vlUInt uiChannels)
{
	vlUInt i, j, k;
	vlByte bTemp;

	for(i = 0; i < uiWidth; i++)
	{
		for(j = 0; j < uiHeight / 2; j++)
		{
			vlByte *pOne = lpImageData + (i + j * uiWidth) * uiChannels;
			vlByte *pTwo = lpImageData + (i + (uiHeight - j - 1) * uiWidth) * uiChannels;

			for(k = 0; k < uiChannels; k++)
			{
				bTemp = pOne[k];
				pOne[k] = pTwo[k];
				pTwo[k] = bTemp;
			}
		}
	}
}


//
// LoadFrame()
// Load an image and prepare it as RGBA data
//
vlByte *LoadFrame(vlChar *lpInputFile, vlUInt *pWidth, vlUInt *pHeight, VTFImageFormat *pSourceFormat)
{
	vlUInt uiImageWidth, uiImageHeight, uiDestWidth, uiDestHeight;
	vlByte *lpSourceData, *lpDistanceData;
	vlBool bFloat, bClipped;
	vlInt iType;
	size_t uiSize;

	if(!ilLoadImage(lpInputFile))
	{
		Print(" Error loading input file %s.\n\n", lpInputFile);
		return 0;
	}

	Print(" Information:\n");
	Print("  Width: %d\n", ilGetInteger(IL_IMAGE_WIDTH));
	Print("  Height: %d\n", ilGetInteger(IL_IMAGE_HEIGHT));
	Print("  BPP: %d\n\n", ilGetInteger(IL_IMAGE_BYTES_PER_PIXEL));

	iType = ilGetInteger(IL_IMAGE_TYPE);
	bFloat = iType == IL_FLOAT || iType == IL_DOUBLE || iType == IL_HALF;
	*pSourceFormat = bFloat ? IMAGE_FORMAT_RGBA32323232F : IMAGE_FORMAT_RGBA8888;

	if(bFloat)
	{
		iType = ilGetInteger(IL_IMAGE_FORMAT);
		CreateOptions.ImageFormat = (iType == IL_RGBA || iType == IL_BGRA) ? AlphaFormat : NormalFormat;
	}
	else
	{
		CreateOptions.ImageFormat = ilGetInteger(IL_IMAGE_BYTES_PER_PIXEL) == 4 ? AlphaFormat : NormalFormat;
	}

	// Convert input file to RGBA.
	if(!ilConvertImage(IL_RGBA, bFloat ? IL_FLOAT : IL_UNSIGNED_BYTE))
	{
		Print("  Error converting input file.\n\n");
		return 0;
	}

	uiImageWidth = (vlUInt)ilGetInteger(IL_IMAGE_WIDTH);
	uiImageHeight = (vlUInt)ilGetInteger(IL_IMAGE_HEIGHT);

	uiSize = (size_t)uiImageWidth * uiImageHeight * 4 * (bFloat ? sizeof(vlSingle) : 1);
	if((lpSourceData = (vlByte *)malloc(uiSize)) == 0)
	{
		Print("  Error allocating image data.\n\n");
		return 0;
	}
	memcpy(lpSourceData, ilGetData(), uiSize);

	// Surround the image with a transparent border.
	if(uiPad != 0)
	{
		vlUInt uiPixel = 4 * (bFloat ? (vlUInt)sizeof(vlSingle) : 1), y;
		vlUInt uiPaddedWidth = uiImageWidth + uiPad * 2, uiPaddedHeight = uiImageHeight + uiPad * 2;
		vlByte *lpPadded = (vlByte *)calloc((size_t)uiPaddedWidth * uiPaddedHeight, uiPixel);

		if(lpPadded == 0)
		{
			Print("  Error allocating padded image.\n\n");
			free(lpSourceData);
			return 0;
		}

		for(y = 0; y < uiImageHeight; y++)
		{
			memcpy(lpPadded + ((size_t)(y + uiPad) * uiPaddedWidth + uiPad) * uiPixel,
				lpSourceData + (size_t)y * uiImageWidth * uiPixel, (size_t)uiImageWidth * uiPixel);
		}

		free(lpSourceData);
		lpSourceData = lpPadded;

		uiImageWidth = uiPaddedWidth;
		uiImageHeight = uiPaddedHeight;
		// The border is transparent, so the texture needs alpha.
		CreateOptions.ImageFormat = AlphaFormat;
	}

	if(bDilate)
	{
		if(bFloat)
			vlImageDilateRGBA32F((vlSingle *)lpSourceData, uiImageWidth, uiImageHeight);
		else
			vlImageDilate(lpSourceData, uiImageWidth, uiImageHeight);
	}

	// Replace the alpha channel with a distance field.
	if(bDistanceAlpha && !bFloat)
	{
		uiDestWidth = uiImageWidth / uiDistanceAlphaReduce;
		uiDestHeight = uiImageHeight / uiDistanceAlphaReduce;

		if(uiDestWidth == 0)
			uiDestWidth = 1;
		if(uiDestHeight == 0)
			uiDestHeight = 1;

		if((lpDistanceData = (vlByte *)malloc(uiDestWidth * uiDestHeight * 4)) == 0)
		{
			Print("  Error allocating distance field.\n\n");
			free(lpSourceData);
			return 0;
		}

		bClipped = vlFalse;

		if(!vlImageConvertToDistanceField(pVTFImage, lpSourceData, lpDistanceData, uiImageWidth, uiImageHeight, uiDestWidth, uiDestHeight, sDistanceAlphaSpread, bDistanceAlphaThreshold, &bClipped))
		{
			Print("  Error creating distance field:\n%s\n\n", vlImageGetLastError(pVTFImage));
			free(lpDistanceData);
			free(lpSourceData);
			return 0;
		}

		if(bClipped)
		{
			Print("  Warning: the distance field reaches the edge of the image and has been clipped.\n");
		}

		free(lpSourceData);
		lpSourceData = lpDistanceData;
		uiImageWidth = uiDestWidth;
		uiImageHeight = uiDestHeight;

		// The distance field always needs an alpha channel.
		CreateOptions.ImageFormat = AlphaFormat;
	}

	*pWidth = uiImageWidth;
	*pHeight = uiImageHeight;
	return lpSourceData;
}

//
// SaveTexture()
// Write the bound vtf to the output path for lpInputFile, plus a vmt if requested.
//
vlBool SaveTexture(vlChar *lpInputFile)
{
	vlUInt i;
	vlChar *lpTemp;
	vlChar lpVTFFile[512];			// Holds output .vtf file name.
	vlChar lpVMTFile[512];			// Holds output .vmt file name.
	vlChar lpVMTBaseTexture[512];	// Holds $basetexture .vmt param.
	vlInt iTest;					// Holds .vmt integer test result.
	vlSingle sTest;					// Holds .vmt float test result.
	vlChar cTest[4096];				// Holds .vmt string test result.

	CreateOutputPath(lpVTFFile, lpInputFile, "vtf");

	Print("  Writing %s...\n", lpVTFFile);
	if(!vlImageSave(pVTFImage, lpVTFFile))
	{
		Print(" Error creating vtf file:\n%s\n\n", vlImageGetLastError(pVTFImage));
		return vlFalse;
	}
	Print("  %s written.\n\n", lpVTFFile);

	// Do we build a material?
	if(lpShader != 0)
	{
		Print(" Creating material:\n");

		// We need to constuct a $basetexture string, to do this we need the path
		// of the vtf file relative to the materials folder.  If we arn't in a
		// materials folder we can't do this.
		if((lpTemp = stristr(lpVTFFile, "materials" PATH_SEPARATOR_STRING)) == 0)
		{
			Print("  Error creating vmt: texture is not in a ..." PATH_SEPARATOR_STRING "materials" PATH_SEPARATOR_STRING " folder.\n\n");
		}
		else
		{
			strcpy(lpVMTFile, lpVTFFile);
			strcpy(strrchr(lpVMTFile, '.'), ".vmt");

			strcpy(lpVMTBaseTexture, lpTemp + strlen("materials" PATH_SEPARATOR_STRING));
			*strrchr(lpVMTBaseTexture, '.') = '\0';
			strrpl(lpVMTBaseTexture, PATH_SEPARATOR, '/');

			vlMaterialCreate(pVMTMaterial, lpShader); // Create the root node.
			vlMaterialGetFirstNode(pVMTMaterial); // Go to the root node.
			vlMaterialAddNodeString(pVMTMaterial, "$basetexture", lpVMTBaseTexture); // Add a string node to the root node.

			// Add the custom parameters.
			for(i = 0; i < uiParameterCount; i++)
			{
				// Figure out if the parameter is a string, single or integer.

				if(sscanf(lpParameters[i][1], "%d%s", &iTest, cTest) == 1)
				{
					// We can interpet the string as an integer, assume it is one.
					vlMaterialAddNodeInteger(pVMTMaterial, lpParameters[i][0], iTest);
				}
				else if(sscanf(lpParameters[i][1], "%f%s", &sTest, cTest) == 1)
				{
					// We can interpet the string as an single, assume it is one.
					vlMaterialAddNodeSingle(pVMTMaterial, lpParameters[i][0], sTest);
				}
				else
				{
					// The string must be a string...
					vlMaterialAddNodeString(pVMTMaterial, lpParameters[i][0], lpParameters[i][1]);
				}
			}

			// Write vmt file.
			Print("  Writing %s...\n", lpVMTFile);
			if(!vlMaterialSave(pVMTMaterial, lpVMTFile))
			{
				Print("Error creating vmt file:\n%s\n\n", vlMaterialGetLastError(pVMTMaterial));
				return vlFalse;
			}
			Print("  %s written.\n\n", lpVMTFile);
		}
	}

	return vlTrue;
}

static int CompareStrings(const void *pA, const void *pB)
{
	return strcmp(*(vlChar * const *)pA, *(vlChar * const *)pB);
}

//
// ProcessAnimation()
// Build one animated vtf from all queued frames, named after the first frame.
//
void ProcessAnimation()
{
	vlUInt i, uiWidth, uiHeight, uiFrameWidth, uiFrameHeight, uiLoaded = 0;
	VTFImageFormat SourceFormat, FrameFormat, ImageFormat = NormalFormat;
	vlByte **lpFrameData;

	if(uiFrameCount == 0)
	{
		return;
	}

	uiProcessed++;

	qsort(lpFrames, uiFrameCount, sizeof(vlChar *), CompareStrings);

	Print("Creating animated texture from %u frames...\n", uiFrameCount);

	if((lpFrameData = (vlByte **)calloc(uiFrameCount, sizeof(vlByte *))) == 0)
	{
		Print(" malloc() failed.\n\n");
		goto cleanup;
	}

	for(i = 0; i < uiFrameCount; i++)
	{
		Print(" Frame %u: %s\n", i, lpFrames[i]);

		if((lpFrameData[i] = LoadFrame(lpFrames[i], &uiFrameWidth, &uiFrameHeight, &FrameFormat)) == 0)
		{
			goto cleanup;
		}
		uiLoaded = i + 1;

		// Any frame with alpha makes the whole texture use the alpha format.
		if(CreateOptions.ImageFormat == AlphaFormat)
		{
			ImageFormat = AlphaFormat;
		}

		if(i == 0)
		{
			uiWidth = uiFrameWidth;
			uiHeight = uiFrameHeight;
			SourceFormat = FrameFormat;
		}
		else if(uiFrameWidth != uiWidth || uiFrameHeight != uiHeight || FrameFormat != SourceFormat)
		{
			Print("  Error: frame is %ux%u but the first frame is %ux%u (all frames must match in size and type).\n\n", uiFrameWidth, uiFrameHeight, uiWidth, uiHeight);
			goto cleanup;
		}
	}

	Print(" Creating texture:\n");

	CreateOptions.ImageFormat = ImageFormat;
	if(!vlImageCreateMultipleEx(pVTFImage, uiWidth, uiHeight, uiFrameCount, 1, 1, lpFrameData, &CreateOptions, SourceFormat))
	{
		Print("  Error creating vtf file:\n%s\n\n", vlImageGetLastError(pVTFImage));
		goto cleanup;
	}

	if(SaveTexture(lpFrames[0]))
	{
		Print("Animated texture processed.\n\n");
		uiCompleted++;
	}

cleanup:
	for(i = 0; i < uiLoaded; i++)
		free(lpFrameData[i]);
	free(lpFrameData);
	for(i = 0; i < uiFrameCount; i++)
		free(lpFrames[i]);
	uiFrameCount = 0;
}

//
// ProcessFile()
// Convert input file to a vtf file and place it in the output folder.
//
void ProcessFile(vlChar *lpInputFile)
{
	vlChar *lpTemp;					// Temp variable for string manipulation.
	vlChar lpVTFFile[512];			// Holds output .vtf file name.
	vlChar lpExportFile[512];		// Holds output export file name.

	vlUInt uiImageWidth, uiImageHeight;	// Dimensions of the image being created.
	vlByte *lpSourceData;				// Image data to create the texture from.

	vlSingle sR, sG, sB;			// Reflectivity.
	vlByte *lpImageData;			// Export data.
	VTFImageFormat DestFormat;		// Export format.
	VTFImageFormat SourceFormat;	// Format of the loaded image data.
	vlBool bFloat;					// Is the image data 32 bit floating point?
	vlUInt uiChannels;				// Bytes per pixel of the export data.

	lpTemp = strrchr(lpInputFile, '.');

	if(bAnimate && (lpTemp == 0 || stricmp(lpTemp, ".vtf") != 0))
	{
		// Queue the frame; the texture is built once all inputs are known.
		if(uiFrameCount < MAX_ITEMS)
		{
			lpFrames[uiFrameCount++] = strdup(lpInputFile);
		}
		else
		{
			Print("Too many animation frames, skipping %s.\n", lpInputFile);
		}
		return;
	}

	uiProcessed++;

	Print("Processing %s...\n", lpInputFile);

	if(lpTemp == 0 || stricmp(lpTemp, ".vtf") != 0)
	{
		if((lpSourceData = LoadFrame(lpInputFile, &uiImageWidth, &uiImageHeight, &SourceFormat)) == 0)
		{
			return;
		}

		Print(" Creating texture:\n");

		if(!vlImageCreateMultipleEx(pVTFImage, uiImageWidth, uiImageHeight, 1, 1, 1, &lpSourceData, &CreateOptions, SourceFormat))
		{
			Print("  Error creating vtf file:\n%s\n\n", vlImageGetLastError(pVTFImage));
			free(lpSourceData);
			return;
		}

		free(lpSourceData);

		if(!SaveTexture(lpInputFile))
		{
			return;
		}
	}
	else
	{
		if(!vlImageLoad(pVTFImage, lpInputFile, vlFalse))
		{
			Print(" Error loading input file:\n%s\n\n", vlImageGetLastError(pVTFImage));
			return;
		}

		Print(" Information:\n");

		// Display input file info.
		Print("  Version: v%u.%u\n", vlImageGetMajorVersion(pVTFImage), vlImageGetMinorVersion(pVTFImage));
		Print("  Size On Disk: %.2f KB\n", (vlSingle)vlImageGetSize(pVTFImage) / 1024.0f);
		Print("  Width: %u\n", vlImageGetWidth(pVTFImage));
		Print("  Height: %u\n", vlImageGetHeight(pVTFImage));
		Print("  Depth: %u\n", vlImageGetDepth(pVTFImage));
		Print("  Frames: %u\n", vlImageGetFrameCount(pVTFImage));
		Print("  Start Frame: %u\n", vlImageGetStartFrame(pVTFImage));
		Print("  Faces: %u\n", vlImageGetFaceCount(pVTFImage));
		Print("  Mipmaps: %u\n", vlImageGetMipmapCount(pVTFImage));
		if(vlImageGetSupportsAuxCompression(pVTFImage) && vlImageGetAuxCompressionLevel(pVTFImage) != VTF_AUX_COMPRESSION_LEVEL_NONE)
		{
			Print("  Compression: %s, level %d\n", vlImageGetAuxCompressionMethod(pVTFImage) == AUX_COMPRESSION_METHOD_ZSTD ? "Zstandard" : "deflate", vlImageGetAuxCompressionLevel(pVTFImage));
		}
		Print("  Flags: %#.8x\n", vlImageGetFlags(pVTFImage));
		Print("  Bumpmap Scale: %.2f\n", vlImageGetBumpmapScale(pVTFImage));
		vlImageGetReflectivity(pVTFImage, &sR, &sG, &sB);
		Print("  Reflectivity: %.2f, %.2f, %.2f\n", sR, sG, sB);
		Print("  Format: %s\n\n", vlImageGetImageFormatInfo(vlImageGetFormat(pVTFImage))->lpName);
		Print("  Resources: %u\n", vlImageGetResourceCount(pVTFImage));

		if(uiKeepMipmaps != 0)
		{
			Print(" Stripping mipmaps:\n");

			if(uiKeepMipmaps < vlImageGetMipmapCount(pVTFImage) && !vlImageTruncateMipmaps(pVTFImage, uiKeepMipmaps))
			{
				Print(" Error stripping mipmaps:\n%s\n\n", vlImageGetLastError(pVTFImage));
				return;
			}

			CreateOutputPath(lpVTFFile, lpInputFile, "vtf");

			Print("  Writing %s...\n", lpVTFFile);
			if(!vlImageSave(pVTFImage, lpVTFFile))
			{
				Print(" Error creating vtf file:\n%s\n\n", vlImageGetLastError(pVTFImage));
				return;
			}
			Print("  %s written.\n\n", lpVTFFile);

			Print("%s processed.\n\n", lpInputFile);

			uiCompleted++;
			return;
		}

		Print(" Creating texture:\n");

		// Figure out which destination format to use.
		bFloat = stricmp(lpExportFormat, "exr") == 0 
			|| stricmp(lpExportFormat, "pfm") == 0
			|| stricmp(lpExportFormat, "hdr") == 0;

		if(bFloat)
		{
			DestFormat = IMAGE_FORMAT_RGBA32323232F;
		}
		else
		{
			DestFormat = (vlImageGetFlags(pVTFImage) & (TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA)) ? IMAGE_FORMAT_RGBA8888 : IMAGE_FORMAT_RGB888;
		}

		uiChannels = bFloat ? 4 * (vlUInt)sizeof(vlSingle) : (DestFormat == IMAGE_FORMAT_RGBA8888 ? 4 : 3);

		// Alocate the required memory to convert the vtf to.
		lpImageData = malloc(vlImageComputeImageSize(vlImageGetWidth(pVTFImage), vlImageGetHeight(pVTFImage), 1, 1, DestFormat));

		if(lpImageData == 0)
		{
			Print(" malloc() failed.\n\n");
			return;
		}

		// Convert the .vtf.
		if(!vlImageConvert(pVTFImage, vlImageGetData(pVTFImage, 0, 0, 0, 0), lpImageData, vlImageGetWidth(pVTFImage), vlImageGetHeight(pVTFImage), vlImageGetFormat(pVTFImage), DestFormat))
		{
			free(lpImageData);

			Print(" Error converting input file:\n%s\n\n", vlImageGetLastError(pVTFImage));
			return;
		}

		// DevIL likes the image data upside down.
		FlipImage(lpImageData, vlImageGetWidth(pVTFImage), vlImageGetHeight(pVTFImage), uiChannels);

		// Create a new image with the converted image data in DevIL.
		if(!ilTexImage(
			vlImageGetWidth(pVTFImage),
			vlImageGetHeight(pVTFImage), 
			1, 
			bFloat ? 4 : (DestFormat == IMAGE_FORMAT_RGBA8888 ? 4 : 3),
			bFloat || DestFormat == IMAGE_FORMAT_RGBA8888 ? IL_RGBA : IL_RGB, 
			bFloat ? IL_FLOAT : IL_UNSIGNED_BYTE,
			lpImageData))
		{
			free(lpImageData);

			Print("  Error creating %s file.\n\n", lpExportFormat);
			return;
		}

		free(lpImageData);

		CreateOutputPath(lpExportFile, lpInputFile, lpExportFormat);

		// Write tga file.
		Print("  Writing %s...\n", lpExportFile);
		if(!ilSaveImage(lpExportFile))
		{
			Print(" Error creating %s file.\n\n", lpExportFormat);
			return;
		}
		Print("  %s written.\n\n", lpExportFile);
	}

	Print("%s processed.\n\n", lpInputFile);

	uiCompleted++;
}

//
// ProcessFile()
// Process all files in the input folder.
//
void ProcessFolder(vlChar *lpInputFolder, vlChar *lpWildcard)
{
	vlChar lpPath[512];

	SDirectoryEntry Entry;
	SDirectorySearch *pSearch;

	Print("Processing %s" PATH_SEPARATOR_STRING "...\n\n", lpInputFolder);

	if(bRecursive)
	{
		pSearch = DirectoryOpen(lpInputFolder, "*");

		if(pSearch != 0)
		{
			while(DirectoryNext(pSearch, &Entry))
			{
				if(strcmp(Entry.cFileName, ".") != 0 && strcmp(Entry.cFileName, "..") != 0)
				{
					sprintf(lpPath, "%s" PATH_SEPARATOR_STRING "%s", lpInputFolder, Entry.cFileName);

					if(Entry.bDirectory)
					{
						ProcessFolder(lpPath, lpWildcard);
					}
				}
			}

			DirectoryClose(pSearch);
		}
	}

	pSearch = DirectoryOpen(lpInputFolder, lpWildcard);

	if(pSearch != 0)
	{
		while(DirectoryNext(pSearch, &Entry))
		{
			if(strcmp(Entry.cFileName, ".") != 0 && strcmp(Entry.cFileName, "..") != 0)
			{
				sprintf(lpPath, "%s" PATH_SEPARATOR_STRING "%s", lpInputFolder, Entry.cFileName);

				if(!Entry.bDirectory)
				{
					ProcessFile(lpPath);
				}
			}
		}

		DirectoryClose(pSearch);
	}

	Print("%s" PATH_SEPARATOR_STRING " processed.\n\n", lpInputFolder);
}
