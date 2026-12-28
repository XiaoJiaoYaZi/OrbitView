import QtQuick
import MapNative 1.0
MapItem {
            latitude: 0
            longitude: 0
            zoom: 1.68
            styleJson: JSON.stringify({
                version: 8,
                projection: {
                    name: "globe"
                },
                sources: {},
                fog: {
                    "space-color": "#030918",
                    "star-intensity": 0
                },
                layers: [
                    {
                        id: "ocean",
                        type: "background",
                        paint: {
                            "background-color": "#030918"
                        }
                    }
                ]
            })
}
