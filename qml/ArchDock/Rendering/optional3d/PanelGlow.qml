import QtQuick
import QtQuick3D

// The light that spreads round what is brighter than white, after the method
// of Qt Quick 3D's own glow (ExtendedSceneEnvironment: its Gaussian weights
// and its smooth upscale) and looking the same, worked out with far fewer
// reads, so a glowing panel costs the graphics card less.
// What is brighter than white is halved and blurred `levels` times. The wide
// blurs change little from one pixel to the next, so they are added up from the
// widest down, each sum in a picture no larger than its own blur's, and the
// last, half the view's size, is all that is read at every pixel. (Jimenez,
// "Next Generation Post Processing in Call of Duty: Advanced Warfare",
// SIGGRAPH 2014, adds its blurs up the same way.) Levels past the reach are not
// drawn at all.
Effect {
    id: glow

    // How often the light is halved and blurred: its reach (3 to 7).
    property int levels: 3
    property bool fine: true
    property real strength: 0.9
    property real intensity: 1.6
    // How many of the view's pixels lie side by side where one does on a
    // display that is not scaled: the first blur steps over as many, and its
    // picture and all after it are no larger for them, so the light reaches as
    // far on every display.
    property real finerPixels: 1
    // Which pass is drawn (glow.frag): the first blur across, which takes only
    // what is brighter than white, the others, the blurs down, a sum of two,
    // the end.
    property int part: 4

    component Picture: Buffer {
        format: Buffer.RGBA16F
        textureFilterOperation: Buffer.Linear
        textureCoordOperation: Buffer.ClampToEdge
        bufferFlags: Buffer.None
    }
    component Read: BufferInput {}
    // One halving of what `finer`, the one before it, blurred: across into
    // `half`, then down into `light`. Then it and every wider one are added to
    // the finer's light, into the finer's `sum`. It names only pictures made
    // before its own: Qt (6.12) keeps the empty name of one that is not yet.
    component Halving: QtObject {
        id: halving
        required property int level
        property var finer: null
        readonly property Buffer half: Picture {
            name: "glow-half-" + halving.level
            sizeMultiplier: Math.pow(0.5, halving.level) / glow.finerPixels
        }
        readonly property Buffer light: Picture {
            name: "glow-light-" + halving.level
            sizeMultiplier: Math.pow(0.5, halving.level) / glow.finerPixels
        }
        readonly property Buffer sum: Picture {
            name: "glow-sum-" + halving.level
            sizeMultiplier: Math.pow(0.5, halving.level) / glow.finerPixels
        }
        readonly property Pass across: Pass {
            shaders: [glowShader]
            commands: halving.finer ? [acrossPart, halving.finerRead] : [brightPart]
            output: halving.half
        }
        readonly property Pass down: Pass {
            shaders: [glowShader]
            commands: [downPart, halving.halfRead]
            output: halving.light
        }
        readonly property Pass add: Pass {
            shaders: [glowShader]
            commands: [sumPart, halving.finerLight, halving.wideLight]
            output: halving.finer ? halving.finer.sum : null
        }
        readonly property BufferInput finerRead: Read { buffer: halving.finer ? halving.finer.light : null }
        readonly property BufferInput halfRead: Read { buffer: halving.half }
        readonly property BufferInput finerLight: Read {
            buffer: halving.finer ? halving.finer.light : null
            sampler: "fineLight"
        }
        // The widest has no wider ones: its sum is its light.
        readonly property BufferInput wideLight: Read {
            buffer: halving.level === glow.levels ? halving.light : halving.sum
            sampler: "wideLight"
        }
    }
    component Part: SetUniformValue { target: "part" }
    readonly property Part brightPart: Part { value: 0 }
    readonly property Part acrossPart: Part { value: 1 }
    readonly property Part downPart: Part { value: 2 }
    readonly property Part sumPart: Part { value: 3 }

    // One shader for every pass (glow.frag says why).
    readonly property Shader glowShader: Shader { stage: Shader.Fragment; shader: "glow.frag" }

    readonly property Halving halving1: Halving { level: 1 }
    readonly property Halving halving2: Halving { level: 2; finer: glow.halving1 }
    readonly property Halving halving3: Halving { level: 3; finer: glow.halving2 }
    readonly property Halving halving4: Halving { level: 4; finer: glow.halving3 }
    readonly property Halving halving5: Halving { level: 5; finer: glow.halving4 }
    readonly property Halving halving6: Halving { level: 6; finer: glow.halving5 }
    readonly property Halving halving7: Halving { level: 7; finer: glow.halving6 }
    readonly property var halvings: [halving1, halving2, halving3, halving4, halving5, halving6, halving7]

    // The shader's names for them (a texture each until its pass gives it).
    property TextureInput fineLight: TextureInput { texture: Texture {} }
    property TextureInput wideLight: TextureInput { texture: Texture {} }

    readonly property BufferInput sumRead: Read { buffer: glow.halving1.sum; sampler: "wideLight" }
    readonly property Pass finishPass: Pass {
        shaders: [glowShader]
        commands: [glow.sumRead]
    }

    passes: {
        const lit = halvings.slice(0, levels)
        const list = []
        for (const halving of lit)
            list.push(halving.across, halving.down)
        for (const halving of lit.slice(1).reverse())
            list.push(halving.add)
        list.push(finishPass)
        return list
    }
}
