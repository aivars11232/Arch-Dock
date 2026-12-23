import QtQuick
import QtQuick3D

// The light that spreads round what is brighter than white, after the method
// of Qt Quick 3D's own glow (ExtendedSceneEnvironment: its Gaussian weights
// and its smooth upscale) and looking the same, worked out with a third of
// the reads, so a glowing panel costs the graphics card less.
// What is brighter than white is halved and blurred `levels` times; the wide
// blurs, which change little from one pixel to the next, are added up in
// small pictures first (far, near), and only the finest is read at every
// pixel. Levels past the reach are not drawn at all.
Effect {
    id: glow

    // How often the light is halved and blurred: its reach (3 to 7).
    property int levels: 3
    property bool fine: true
    property real strength: 0.9
    property real intensity: 1.6
    // Which pass is drawn (glow.frag): the first blur across, which takes only
    // what is brighter than white, the others, the blurs down, the two sums,
    // the end.
    property int part: 5

    component Picture: Buffer {
        format: Buffer.RGBA16F
        textureFilterOperation: Buffer.Linear
        textureCoordOperation: Buffer.ClampToEdge
        bufferFlags: Buffer.None
    }
    component Read: BufferInput {}
    // One halving: across into `half`, then down into `light`.
    component Halving: QtObject {
        id: halving
        required property int level
        property Buffer source: null
        readonly property Buffer half: Picture {
            name: "glow-half-" + halving.level
            sizeMultiplier: Math.pow(0.5, halving.level)
        }
        readonly property Buffer light: Picture {
            name: "glow-light-" + halving.level
            sizeMultiplier: Math.pow(0.5, halving.level)
        }
        readonly property Pass across: Pass {
            shaders: [glowShader]
            commands: halving.source ? [acrossPart, halving.reading] : [brightPart]
            output: halving.half
        }
        readonly property Pass down: Pass {
            shaders: [glowShader]
            commands: [downPart, halving.halfRead]
            output: halving.light
        }
        readonly property BufferInput reading: Read { buffer: halving.source }
        readonly property BufferInput halfRead: Read { buffer: halving.half }
        // Its light, for the passes that add the levels up.
        readonly property BufferInput input: Read { buffer: halving.light; sampler: "light" + halving.level }
    }
    component Part: SetUniformValue { target: "part" }
    readonly property Part brightPart: Part { value: 0 }
    readonly property Part acrossPart: Part { value: 1 }
    readonly property Part downPart: Part { value: 2 }
    readonly property Part farPart: Part { value: 3 }
    readonly property Part nearPart: Part { value: 4 }

    // One shader for every pass (glow.frag says why).
    readonly property Shader glowShader: Shader { stage: Shader.Fragment; shader: "glow.frag" }

    readonly property Halving halving1: Halving { level: 1 }
    readonly property Halving halving2: Halving { level: 2; source: glow.halving1.light }
    readonly property Halving halving3: Halving { level: 3; source: glow.halving2.light }
    readonly property Halving halving4: Halving { level: 4; source: glow.halving3.light }
    readonly property Halving halving5: Halving { level: 5; source: glow.halving4.light }
    readonly property Halving halving6: Halving { level: 6; source: glow.halving5.light }
    readonly property Halving halving7: Halving { level: 7; source: glow.halving6.light }
    readonly property var halvings: [halving1, halving2, halving3, halving4, halving5, halving6, halving7]

    // The shader's names for them (a texture each until its pass gives it).
    property TextureInput light1: TextureInput { texture: Texture {} }
    property TextureInput light2: TextureInput { texture: Texture {} }
    property TextureInput light3: TextureInput { texture: Texture {} }
    property TextureInput light4: TextureInput { texture: Texture {} }
    property TextureInput light5: TextureInput { texture: Texture {} }
    property TextureInput light6: TextureInput { texture: Texture {} }
    property TextureInput light7: TextureInput { texture: Texture {} }
    property TextureInput farLight: TextureInput { texture: Texture {} }
    property TextureInput nearLight: TextureInput { texture: Texture {} }

    // Levels 4 and up added up at a quarter of the size; levels 2 and 3 and
    // those at half of it.
    readonly property Buffer farPicture: Picture { name: "glow-far"; sizeMultiplier: 0.25 }
    readonly property Buffer nearPicture: Picture { name: "glow-near"; sizeMultiplier: 0.5 }
    readonly property Pass farPass: Pass {
        shaders: [glowShader]
        commands: [farPart].concat(glow.halvings.slice(3, glow.levels).map(function(halving) { return halving.input }))
        output: glow.farPicture
    }
    readonly property Pass nearPass: Pass {
        shaders: [glowShader]
        commands: [nearPart, glow.halving2.input, glow.halving3.input].concat(glow.levels > 3 ? [glow.farRead] : [])
        output: glow.nearPicture
    }
    readonly property BufferInput farRead: Read { buffer: glow.farPicture; sampler: "farLight" }
    readonly property BufferInput nearRead: Read { buffer: glow.nearPicture; sampler: "nearLight" }
    readonly property Pass finishPass: Pass {
        shaders: [glowShader]
        commands: [glow.halving1.input, glow.nearRead]
    }

    passes: {
        const list = []
        for (const halving of halvings.slice(0, levels))
            list.push(halving.across, halving.down)
        if (levels > 3)
            list.push(farPass)
        list.push(nearPass, finishPass)
        return list
    }
}
