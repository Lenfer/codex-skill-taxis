import AppKit

for (label, cursor) in [("forbidden", NSCursor.operationNotAllowed), ("move", NSCursor.closedHand), ("arrow", NSCursor.arrow)] {
    let image = cursor.image
    print(label, "size", image.size, "hotSpot", cursor.hotSpot)
    if let imageData = image.tiffRepresentation, let rep = NSBitmapImageRep(data:imageData),
       let png = rep.representation(using: .png, properties: [:]) {
        try png.write(to:URL(fileURLWithPath: "assets/" + label + ".png"))
    }
}
