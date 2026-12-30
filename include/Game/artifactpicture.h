#ifndef HOMM3_ARTIFACTPICTURE_H
#define HOMM3_ARTIFACTPICTURE_H

#include "fixed_ints.h"

class heroWindow;
class iconWidget;
struct type_artifact;

// The picture that stands for an artifact: its frame of artifact.def or,
// for a spell scroll in the HD edition (UI.Ext.SpellScroll), the picture
// of its spell. Every window with artifacts takes the picture from here,
// as do the reward boxes and the pointer that carries an artifact.
struct TArtifactPicture {
    // A name for ResourceManager::GetSprite.
    const char* m_sprite;
    i32 m_frame;
};

TArtifactPicture GetArtifactPicture(const type_artifact& artifact);

// Whether that is the picture of a spell.
bool ShowsSpellPicture(const type_artifact& artifact);

// Show the picture on an icon, or on the icon with this widget ID in a
// window. The icon may have shown a scroll before; artifact.def's own
// marks, ARTIFACT_LOCKED_FRAME and ARTIFACT_HIGHLIGHT_FRAME, go through
// here too, as an artifact of that number.
void SetArtifactIcon(iconWidget& icon, const type_artifact& artifact);
void SetArtifactIcon(heroWindow& window, i32 widgetId,
                     const type_artifact& artifact);

// The pointer carries the artifact.
void SetArtifactPointer(const type_artifact& artifact);

#endif
