# Graphics, sound, resources and image processing

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

`ClearMemSample` can stop playback and release the sound resource. It also clears the resource pointer in a local copy of the sample. The caller still holds the original pointer.

## [src/Game/bitmap8.cpp](../../src/Game/bitmap8.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`Bitmap8Bit`](../../src/Game/bitmap8.cpp#L1) | Never called | SoD 3.1 | Implements indexed bitmap storage and PCX input and output. The game uses other bitmap classes. |

## [src/Game/forcefeedback.cpp](../../src/Game/forcefeedback.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`t_impl::get_boundary`](../../src/Game/forcefeedback.cpp#L194) | Never called | SoD 3.1 | Converts the force-feedback enclosure back to client coordinates. |
| [`t_impl::move`](../../src/Game/forcefeedback.cpp#L205) | Never called | SoD 3.1 | Moves the enclosure and saves its new bounds only if the device accepts them. |
| [`t_impl::change_parameters`](../../src/Game/forcefeedback.cpp#L220) | Never called | SoD 3.1 | Changes the enclosure while retaining the clipping mask, inner effect and angle. |
| [`t_enclosure::get_boundary`](../../src/Game/forcefeedback.cpp#L268) | Never called | SoD 3.1 | Exposes the current rectangle. The game activates enclosures without querying it. |
| [`t_enclosure::move`](../../src/Game/forcefeedback.cpp#L285) | Never called | SoD 3.1 | Moves one enclosure independently of the game window. |
| [`t_enclosure::change_parameters`](../../src/Game/forcefeedback.cpp#L292) | Never called | SoD 3.1 | Changes an existing enclosure's boundary and walls. |

## [src/Game/soundmgr.cpp](../../src/Game/soundmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`openSound`](../../src/Game/soundmgr.cpp#L235) | Never read | SoD 3.1 | Clears the failed driver pointer before returning a literal null. |
| [`ClearMemSample`](../../src/Game/soundmgr.cpp#L582) | Never read | SoD 3.1 | Nulls the resource pointer in a sample passed by value. This does not clear the caller's pointer. |
| [`ThreadResumeStream`](../../src/Game/soundmgr.cpp#L819) | Never called | Complete | Would reopen the current stream and fade up to nine tenths of its volume. ResumeStream queues a different worker. |

## [src/Game/wingraph.cpp](../../src/Game/wingraph.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`_DEBUG`](../../src/Game/wingraph.cpp#L6) | Debug only | SoD 3.1 | Provides the formatting support for the paint rectangle diagnostic. |
| [`DDBlitToFront`](../../src/Game/wingraph.cpp#L459) | Debug only | SoD 3.1 | Traces a lost surface or display mode change while copying to the front surface. |
| [`DDBlitFromFront`](../../src/Game/wingraph.cpp#L499) | Debug only | SoD 3.1 | Traces the same failures while copying from the front surface. |
| [`DDBlit`](../../src/Game/wingraph.cpp#L541) | Debug only | SoD 3.1 | Reports a lost surface during a general blit. |
| [`DDRestoreSurfaces`](../../src/Game/wingraph.cpp#L1096) | Debug only | SoD 3.1 | Prints the name of each lost surface before restoring it. |
| [`AppPaint`](../../src/Game/wingraph.cpp#L1277) | Never read | SoD 3.1 | Stores the device context returned by BeginPaint in hdc. The paint path ignores the handle. |
| [`AppPaint`](../../src/Game/wingraph.cpp#L1278) | Debug only | SoD 3.1 | Prints the rectangle that needs repainting to the debugger. |

## [src/ResourceManager/csprite.cpp](../../src/ResourceManager/csprite.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CSprite::clear`](../../src/ResourceManager/csprite.cpp#L55) | Never called | SoD 3.1 | Releases storage and resets the pointers while leaving the sequence count unchanged. |

## [src/ResourceManager/font.cpp](../../src/ResourceManager/font.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`font::font`](../../src/ResourceManager/font.cpp#L13) | Never called | SoD 3.1 | Creates a font with no glyph data. The loaded fonts use another constructor. |

## [src/ResourceManager/lodfile.cpp](../../src/ResourceManager/lodfile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`LODFile::deleteItem`](../../src/ResourceManager/lodfile.cpp#L218) | Never called | SoD 3.1 | Removes a directory entry and clears the final slot. The payload remains in the archive. |
| [`LODFile::pack`](../../src/ResourceManager/lodfile.cpp#L348) | Never called | SoD 3.1 | Copies stored bytes to packed.lod, then removes empty or nameless entries from the new directory. |

## [src/ResourceManager/resourcemanager.cpp](../../src/ResourceManager/resourcemanager.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`ResourceManager::GetResource`](../../src/ResourceManager/resourcemanager.cpp#L1022) | Never called | SoD 3.1 | Loads generic data by checking the cache, loose files and bitmap archives in turn. It is the only client of TGenericResource. |
| [`GetBackdrop24`](../../src/ResourceManager/resourcemanager.cpp#L2054) | Never called | SoD 3.1 | Draws a 24-bit background even though its error message calls the image an 8-bit bitmap. |
| [`ResourceManager::Report`](../../src/ResourceManager/resourcemanager.cpp#L2113) | Never called | Complete | Writes one line per cache entry with its key, resource name, type and reference count. |
| [`GetReferenceCount`](../../src/ResourceManager/resourcemanager.cpp#L2133) | Never called | SoD 3.1 | Exposes the count for the unused cache report. Reference counting itself is live. |
| [`resource::Dispose`](../../src/ResourceManager/resourcemanager.cpp#L2150) | Debug only | SoD 3.1 | Reports a resource missing from the cache. |
| [`resource::Dispose`](../../src/ResourceManager/resourcemanager.cpp#L2162) | Debug only | SoD 3.1 | Reports an attempt to dispose of a resource the manager does not own. |

## [src/ResourceManager/textresource.cpp](../../src/ResourceManager/textresource.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TTextResource`](../../src/ResourceManager/textresource.cpp#L7) | Never called | SoD 3.1 | Constructs an empty text resource outside the cache. |
| [`TSpreadsheetResource`](../../src/ResourceManager/textresource.cpp#L97) | Never called | SoD 3.1 | Constructs an empty table outside the cache. |

## [vendor/victor-4.11/cover.c](../../vendor/victor-4.11/cover.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`covertwo`](../../vendor/victor-4.11/cover.c#L14) | Never called | SoD 3.1 | Overlays the second pixel when its mean component value exceeds a threshold. |

## [vendor/victor-4.11/onebit.c](../../vendor/victor-4.11/onebit.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`drawRepBits_`](../../vendor/victor-4.11/onebit.c#L62) | Never called | SoD 3.1 | Writes a run of bits into a row for monochrome image decoding. |
| [`victorClearBits`](../../vendor/victor-4.11/onebit.c#L92) | Never called | SoD 3.1 | Clears an inclusive bit range for the monochrome resampler. |

## [vendor/victor-4.11/rgbtopal.c](../../vendor/victor-4.11/rgbtopal.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`convertpaltorgb`](../../vendor/victor-4.11/rgbtopal.c#L36) | Never called | SoD 3.1 | Expands palette indices into 24-bit pixels one row at a time. |
| [`processPaletteColorImage`](../../vendor/victor-4.11/rgbtopal.c#L84) | Never called | SoD 3.1 | Runs an RGB operation on the selected area of a palette image and quantizes the result. |

## [vendor/victor-4.11/savejpg.c](../../vendor/victor-4.11/savejpg.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`m_nextMarker`](../../vendor/victor-4.11/savejpg.c#L136) | Never read | SoD 3.1 | Reserves the expected JPEG restart marker. The decoder accepts any restart marker. |

## [vendor/victor-4.11/wtavg.c](../../vendor/victor-4.11/wtavg.c)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`wtavgtwo`](../../vendor/victor-4.11/wtavg.c#L11) | Never called | SoD 3.1 | Blends two byte rows using complementary percentage weights. The second row can also hold the output. |
| [`wtaverage`](../../vendor/victor-4.11/wtavg.c#L24) | Never called | SoD 3.1 | Combines two images using the requested percentage of the first image and the balance of the second. |
