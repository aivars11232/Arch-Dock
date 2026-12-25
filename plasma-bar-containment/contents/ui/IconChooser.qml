// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.iconthemes as KIconThemes

// KDE's icon chooser: an icon of the theme, or a picture of the viewer's own.
Item {
    signal chosen(string icon)
    function open() { dialog.open() }
    KIconThemes.IconDialog {
        id: dialog
        onIconNameChanged: iconName => {
            if (iconName.length > 0)
                chosen(iconName)
        }
    }
}
