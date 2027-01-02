// A dialog of the tests' own: which troops, and how many of them. It takes
// the table of the map editor's creature stack dialog, one with a combo, an
// edit and a spin.
#ifndef HOMM3_TESTS_TROOPSDIALOG_H
#define HOMM3_TESTS_TROOPSDIALOG_H

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

#include <algorithm>
#include <cstdlib>

class TroopsDialog : public dialogs::Dialog {
public:
    enum { kMost = 9999 };

    TroopsDialog(const utf8::Text& troops, i32 quantity)
        : Dialog(IDD_EDIT_CREATURE_STACK), m_troops(troops), m_quantity(quantity)
    {
        onFocusLost(IDC_STACK_QUANTITY_EDIT, &TroopsDialog::onQuantityDone);
    }

    // What the player chose with OK.
    const utf8::Text& troops() const { return m_troops; }
    i32 quantity() const { return m_quantity; }

    dialogs::Combo& m_typeCombo = get<dialogs::Combo>(IDC_TYPE_COMBO);
    dialogs::Edit& m_quantityEdit = get<dialogs::Edit>(IDC_STACK_QUANTITY_EDIT);
    dialogs::Spin& m_quantitySpin = get<dialogs::Spin>(IDC_STACK_QUANTITY_SPIN);

protected:
    void onInit() override
    {
        setText("Troops");
        control(IDOK).setText("OK");
        control(IDCANCEL).setText("Cancel");
        control(IDC_TYPE_STATIC).setText("&Type:");
        control(IDC_QUANTITY_STATIC).setText("&Quantity:");
        Dialog::onInit();
        for (const char* name : { "Archer", "Griffin", "Angel", "Centaur", "Dwarf", "Elf", "Peasant" }) {
            const i32 index = m_typeCombo.add(utf8::View::parse(name));
            if (m_troops == utf8::View::parse(name))
                m_typeCombo.select(index);
        }
        m_quantityEdit.setLimit(4);
        m_quantityEdit.setText(utf8::Text::number(m_quantity));
        m_quantitySpin.setRange(1, kMost);
    }

    void onOK() override
    {
        Dialog::onOK();
        m_troops = m_typeCombo.text();
        m_quantity = typedQuantity();
    }

private:
    i32 typedQuantity() const { return std::clamp(utf8::integer(m_quantityEdit.text()), 1, i32{ kMost }); }

    // Leaving the edit writes the nearest number that is allowed.
    void onQuantityDone() { m_quantityEdit.setText(utf8::Text::number(typedQuantity())); }

    utf8::Text m_troops;
    i32 m_quantity;
};

#endif
