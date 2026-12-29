import QtQuick
import QtQuick.Layouts
import "kit"

// Scrolling page body.
PawScroll {
    id: page
    default property alias items: column.data
    contentWidth: availableWidth
    ColumnLayout { id: column; width: page.availableWidth; spacing: 8 }
}
