# Graphics, sound and resources

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

`ClearMemSample` can stop playback and release the sound resource. It also clears the resource pointer in a local copy of the sample. The caller still holds the original pointer.

## [src/Game/bitmap8.cpp](../../src/Game/bitmap8.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`Bitmap8Bit`](../../src/Game/bitmap8.cpp#L1) | Never called | SoD 3.1 | Implements indexed bitmap storage and PCX input. The game uses other bitmap classes. |

## [src/Game/soundmgr.cpp](../../src/Game/soundmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`ClearMemSample`](../../src/Game/soundmgr.cpp#L511) | Never read | SoD 3.1 | Nulls the resource pointer in a sample passed by value. This does not clear the caller's pointer. |
| [`ThreadResumeStream`](../../src/Game/soundmgr.cpp#L749) | Never called | Complete | Would reopen the current stream and fade up to nine tenths of its volume. ResumeStream queues a different worker. |

## [src/ResourceManager/csprite.cpp](../../src/ResourceManager/csprite.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CSprite::clear`](../../src/ResourceManager/csprite.cpp#L57) | Never called | SoD 3.1 | Releases storage and resets the pointers while leaving the sequence count unchanged. |

## [src/ResourceManager/font.cpp](../../src/ResourceManager/font.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`font::font`](../../src/ResourceManager/font.cpp#L18) | Never called | SoD 3.1 | Creates a font with no glyph data. The loaded fonts use another constructor. |

## [src/ResourceManager/lodfile.cpp](../../src/ResourceManager/lodfile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`LODFile::deleteItem`](../../src/ResourceManager/lodfile.cpp#L224) | Never called | SoD 3.1 | Removes a directory entry and clears the final slot. The payload remains in the archive. |
| [`LODFile::pack`](../../src/ResourceManager/lodfile.cpp#L355) | Never called | SoD 3.1 | Copies stored bytes to packed.lod, then removes empty or nameless entries from the new directory. |

## [src/ResourceManager/resourcemanager.cpp](../../src/ResourceManager/resourcemanager.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`ResourceManager::GetResource`](../../src/ResourceManager/resourcemanager.cpp#L1038) | Never called | SoD 3.1 | Loads generic data by checking the cache, loose files and bitmap archives in turn. It is the only client of TGenericResource. |
| [`GetBackdrop24`](../../src/ResourceManager/resourcemanager.cpp#L2099) | Never called | SoD 3.1 | Draws a 24-bit background even though its error message calls the image an 8-bit bitmap. |
| [`ResourceManager::Report`](../../src/ResourceManager/resourcemanager.cpp#L2150) | Never called | Complete | Writes one line per cache entry with its key, resource name, type and reference count. |
| [`GetReferenceCount`](../../src/ResourceManager/resourcemanager.cpp#L2170) | Never called | SoD 3.1 | Exposes the count for the unused cache report. Reference counting itself is live. |
| [`resource::Dispose`](../../src/ResourceManager/resourcemanager.cpp#L2189) | Debug only | SoD 3.1 | Reports a resource missing from the cache. |
| [`resource::Dispose`](../../src/ResourceManager/resourcemanager.cpp#L2201) | Debug only | SoD 3.1 | Reports an attempt to dispose of a resource the manager does not own. |

## [src/ResourceManager/textresource.cpp](../../src/ResourceManager/textresource.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TTextResource`](../../src/ResourceManager/textresource.cpp#L7) | Never called | SoD 3.1 | Constructs an empty text resource outside the cache. |
| [`TSpreadsheetResource`](../../src/ResourceManager/textresource.cpp#L97) | Never called | SoD 3.1 | Constructs an empty table outside the cache. |
