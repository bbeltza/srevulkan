// Shaders for vulkan
// They're just modified versions of D3D11 and D3D12's shaders
    // Other than that, they're the same, just having the correct resource layouts (push constants...), writing to `gl_PointSize`,
    //  and flooring the output vertex coordinates unlike in D3D: Vulkan's rasterizer rules are a little different...
// The commands for compiling the shaders are in `vkshaders.c` (with glslc)

struct D1input
{
    float4 transform: POSITION0;
    float2 anchor: POSITION1;
    float4 color: COLOR;
    float angle: PSIZE;

    float2 tuv: TEXCOORD0;
    float2 toffset: TEXCOORD1;
};

struct D2input
{
    float2 position: POSITION;
    float2 uv: TEXCOORD;
    float4 color: COLOR;
};

struct PSinput
{
    float4 vposition: SV_POSITION;

    float4 color: COLOR;
    float2 tuv: TEXCOORD0;

    [[vk::builtin("PointSize")]]
    float vptsize: PSIZE;
};

SamplerState sstate: register(s0);
Texture2D tex: register(t0);

[[vk::push_constant]]
cbuffer CBuniforms {
    float4x4 VIEWPORT;
    float2 CAMERA;
};

PSinput D1main(D1input input, uint vid: SV_VertexID)
{
    static float4 VERTICES[] =
    {
        float4(0, 0, 0, 1),
        float4(1, 0, 0, 1),
        float4(0, 1, 0, 1),
        float4(1, 1, 0, 1)
    };

    float4x4 transform = float4x4(
        input.transform.z, 0, 0, 0,
        0, input.transform.w, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    );

    float cx = cos(input.angle);
    float sx = sin(input.angle);
    float4x4 rotation = float4x4(
        cx, sx, 0, 0,
        -sx, cx, 0, 0,
        0, 0, 1, 0,
        input.transform.xy, 0, 1 
    );

    float4 vert = VERTICES[vid] - float4(input.anchor, 0.0, 0.0);
    vert = mul(vert, mul(transform, rotation));
    vert = floor(vert * VIEWPORT[2][2] + float4(CAMERA, 0, 0));
    vert.w = 1;
    vert = mul(VIEWPORT, vert);

    PSinput output = {
        vert,
        input.color,
        VERTICES[vid].xy * input.tuv + input.toffset,
        1.0f
    };
    return output;
}

PSinput D2main(D2input input)
{
    float4 vert = float4(input.position, 0, 1);
    vert.xy = floor(vert.xy * VIEWPORT[2][2] + float4(CAMERA, 0, 0));
    vert.w = 1;
    vert = mul(VIEWPORT, vert);

    PSinput output = {
        vert,
        input.color,
        input.uv,
        1.0f
    };
    return output;
}

float4 PSmain(PSinput input): SV_TARGET
{
    return tex.Sample(sstate, input.tuv) * input.color;
}