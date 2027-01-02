// Trait names outlive the resource they are read from.
#ifndef HOMM3_EDITOR_TRAITNAMES_H
#define HOMM3_EDITOR_TRAITNAMES_H

#include "exceptions.h"
#include "resourceptr.h"
#include "textresource.h"

template<class Trait, size_t N>
void loadTraitNames(utf8::View file, Trait (&traits)[N])
{
    TResourcePtr<TTextResource> text(ResourceManager::GetText(file));
    if (!text.get())
        throw TRuntimeError();
    for (size_t i = 0; i < N; ++i)
        traits[i].m_name = ResourceManager::KeepText(text->GetText(i));
}

#endif
