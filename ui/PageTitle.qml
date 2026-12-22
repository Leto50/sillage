import QtQuick

// The name of a page. Every page places it at `T.titleTop`, so it stays put from one to the next.
LabelText {
    font.pixelSize: T.pageTitle
    font.bold: true
    font.letterSpacing: T.pageTitle * -0.043
    verticalAlignment: Text.AlignTop
}
