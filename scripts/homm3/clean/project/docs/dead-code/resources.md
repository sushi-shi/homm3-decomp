# Graphics, sound, resources and image processing

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

Separate a discarded return code from the operation itself. A seek can move a file position, a release can free a surface and a blit can draw pixels even if no one checks the result.

## [src/Game/binkmanager.cpp](../../src/Game/binkmanager.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `GetBinkFilePtr` | Never read | SoD 3.1 | Saves each seek result in filePos without using it. The seeks still move the file position. |

## [src/Game/bitmap8.cpp](../../src/Game/bitmap8.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `Bitmap8Bit` | Never called | SoD 3.1 | Implements indexed bitmap storage and PCX input and output. The game uses other bitmap classes. |

## [src/Game/forcefeedback.cpp](../../src/Game/forcefeedback.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `t_impl::get_boundary` | Never called | SoD 3.1 | Converts the force-feedback enclosure back to client coordinates. |
| `t_impl::move` | Never called | SoD 3.1 | Moves the enclosure and saves its new bounds only if the device accepts them. |
| `t_impl::change_parameters` | Never called | SoD 3.1 | Changes the enclosure while retaining the clipping mask, inner effect and angle. |
| `t_enclosure::get_boundary` | Never called | SoD 3.1 | Exposes the current rectangle. The game activates enclosures without querying it. |
| `t_enclosure::move` | Never called | SoD 3.1 | Moves one enclosure independently of the game window. |
| `t_enclosure::change_parameters` | Never called | SoD 3.1 | Changes an existing enclosure's boundary and walls. |

## [src/Game/smackmgr.cpp](../../src/Game/smackmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `VideoSoundOnOff` | Never read | SoD 3.1 | Saves the first active video in each branch. The local copies are ignored. |
| `GetSmackFilePtr` | Never read | SoD 3.1 | Seeks to the clip and saves the returned file position without reading it. |

## [src/Game/soundmgr.cpp](../../src/Game/soundmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `openSound` | Never read | SoD 3.1 | Fetches the Miles window handle before opening the audio driver. The local handle is unused. |
| `openSound` | Never read | SoD 3.1 | Clears the failed driver pointer before returning a literal null. |
| `ClearMemSample` | Never read | SoD 3.1 | Nulls the resource pointer in a sample passed by value. This does not clear the caller's pointer. |
| `ThreadResumeStream` | Never called | Complete | Would reopen the current stream and fade up to nine tenths of its volume. ResumeStream queues a different worker. |

## [src/Game/wingraph.cpp](../../src/Game/wingraph.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `_DEBUG` | Debug only | SoD 3.1 | Provides the formatting support for the paint rectangle diagnostic. |
| `DDBlitToFront` | Debug only | SoD 3.1 | Traces a lost surface or display mode change while copying to the front surface. |
| `DDBlitFromFront` | Debug only | SoD 3.1 | Traces the same failures while copying from the front surface. |
| `DDBlit` | Debug only | SoD 3.1 | Reports a lost surface during a general blit. |
| `DDReleaseMouseSurfaces` | Never read | SoD 3.1 | Releases the mouse surfaces and saves each return value without checking it. |
| `DDSD` | Never read | SoD 3.1 | Saves the result of restoring the display mode and clears another local. Neither affects error handling. |
| `DDRestoreSurfaces` | Debug only | SoD 3.1 | Prints the name of each lost surface before restoring it. |
| `AppPaint` | Never read | SoD 3.1 | Stores the device context returned by BeginPaint in hdc. The paint path ignores the handle. |
| `AppPaint` | Debug only | SoD 3.1 | Prints the rectangle that needs repainting to the debugger. |

## [src/ResourceManager/bitmap16.cpp](../../src/ResourceManager/bitmap16.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `Bitmap16Bit::Colorize` | Never read | SoD 3.1 | Stores the largest color component as brightness. Only hue and saturation carry over to the image. |

## [src/ResourceManager/bitmap816.cpp](../../src/ResourceManager/bitmap816.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `Bitmap816::zBufferDraw` | Never read | SoD 3.1 | Fetches the palette. Nonzero pixels write an object ID into the depth buffer without converting the color. |

## [src/ResourceManager/csprite.cpp](../../src/ResourceManager/csprite.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CSprite::clear` | Never called | SoD 3.1 | Releases storage and resets the pointers while leaving the sequence count unchanged. |

## [src/ResourceManager/cspriteframe.cpp](../../src/ResourceManager/cspriteframe.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `DrawAdvObjShadowImpl` | Never read | SoD 3.1 | Takes a palette pointer. Drawing a shadow modifies the destination without looking up a sprite color. |
| `DrawTileShadow` | Never read | SoD 3.1 | Keeps a palette pointer unused by the tile shadow. |
| `DrawAdvObjShadowScaled50` | Never read | SoD 3.1 | Fetches the palette for a half-size shadow without reading its colors. |
| `DrawAdvObjShadowScaled25` | Never read | SoD 3.1 | Fetches the palette for a quarter-size shadow without reading its colors. |

## [src/ResourceManager/font.cpp](../../src/ResourceManager/font.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `font::font` | Never called | SoD 3.1 | Creates a font with no glyph data. The loaded fonts use another constructor. |

## [src/ResourceManager/lodfile.cpp](../../src/ResourceManager/lodfile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `LODFile::deleteItem` | Never called | SoD 3.1 | Removes a directory entry and clears the final slot. The payload remains in the archive. |
| `LODFile::deleteItem` | Never read | SoD 3.1 | Clears two locals before looking up the item. The removal uses neither local. |
| `LODFile::pack` | Never called | SoD 3.1 | Copies stored bytes to packed.lod, then removes empty or nameless entries from the new directory. |

## [src/ResourceManager/resourcemanager.cpp](../../src/ResourceManager/resourcemanager.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `ResourceManager::GetResource` | Never called | SoD 3.1 | Loads generic data by checking the cache, loose files and bitmap archives in turn. It is the only client of TGenericResource. |
| `ResourceManager::GetSprite` | Never read | SoD 3.1 | Keeps default.def as a possible fallback name. The sprite lookup never reads this copy. |
| `GetBackdrop24` | Never called | SoD 3.1 | Draws a 24-bit background even though its error message calls the image an 8-bit bitmap. |
| `ResourceManager::Report` | Never called | Complete | Writes one line per cache entry with its key, resource name, type and reference count. |
| `GetReferenceCount` | Never called | SoD 3.1 | Exposes the count for the unused cache report. Reference counting itself is live. |
| `resource::Dispose` | Debug only | SoD 3.1 | Reports a resource missing from the cache. |
| `resource::Dispose` | Debug only | SoD 3.1 | Reports an attempt to dispose of a resource the manager does not own. |

## [src/ResourceManager/textresource.cpp](../../src/ResourceManager/textresource.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TTextResource` | Never called | SoD 3.1 | Constructs an empty text resource outside the cache. |
| `TSpreadsheetResource` | Never called | SoD 3.1 | Constructs an empty table outside the cache. |

## [vendor/victor-4.11/cover.c](../../vendor/victor-4.11/cover.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `covertwo` | Never called | SoD 3.1 | Overlays the second pixel when its mean component value exceeds a threshold. |

## [vendor/victor-4.11/onebit.c](../../vendor/victor-4.11/onebit.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `drawRepBits_` | Never called | SoD 3.1 | Writes a run of bits into a row for monochrome image decoding. |
| `victorClearBits` | Never called | SoD 3.1 | Clears an inclusive bit range for the monochrome resampler. |

## [vendor/victor-4.11/rgbtopal.c](../../vendor/victor-4.11/rgbtopal.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `convertpaltorgb` | Never called | SoD 3.1 | Expands palette indices into 24-bit pixels one row at a time. |
| `processPaletteColorImage` | Never called | SoD 3.1 | Runs an RGB operation on the selected area of a palette image and quantizes the result. |

## [vendor/victor-4.11/savejpg.c](../../vendor/victor-4.11/savejpg.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `m_nextMarker` | Never read | SoD 3.1 | Reserves the expected JPEG restart marker. The decoder accepts any restart marker. |

## [vendor/victor-4.11/wtavg.c](../../vendor/victor-4.11/wtavg.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `wtavgtwo` | Never called | SoD 3.1 | Blends two byte rows using complementary percentage weights. The second row can also hold the output. |
| `wtaverage` | Never called | SoD 3.1 | Combines two images using the requested percentage of the first image and the balance of the second. |
