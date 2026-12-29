import QtQuick

// PropertyAction writes synchronously without removing a consumer's QML binding.
PropertyAction {
    property: "value"
    function apply(next) {
        value = next
        start()
    }
}
