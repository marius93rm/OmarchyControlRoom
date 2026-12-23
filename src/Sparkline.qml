import QtQuick

Canvas {
    property color color: theme.accent
    property bool preview: false
    property var values: []
    implicitHeight: 22
    onPaint: {
        const ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        let points = []
        if (values && values.length > 1) {
            for (let i = 0; i < values.length; ++i)
                points.push(Number(values[i]))
        } else if (preview) {
            points = [0.74, 0.56, 0.68, 0.34, 0.49, 0.42, 0.62, 0.27, 0.39, 0.24]
        } else {
            return
        }
        const minimum = Math.min(...points)
        const maximum = Math.max(...points)
        const spread = maximum - minimum || 1
        ctx.strokeStyle = color
        ctx.lineWidth = 1.5
        ctx.beginPath()
        for (let i = 0; i < points.length; ++i) {
            const x = i * width / (points.length - 1)
            const y = height - ((points[i] - minimum) / spread) * (height - 3) - 1.5
            if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
        }
        ctx.stroke()
    }
    onValuesChanged: requestPaint()
    onPreviewChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
}
