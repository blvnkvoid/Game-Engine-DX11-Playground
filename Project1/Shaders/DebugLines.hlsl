
cbuffer DebugCamera : register(b0)
{
    float4x4 view;
    float4x4 projection;
};

struct VSInput
{
    float3 position : POSITION;
    float4 color    : COLOR;
};

struct PSInput
{
    float4 position : SV_POSITION;
    float4 color    : COLOR;
};

PSInput VSMain(VSInput input)
{
    PSInput output;

    float4 worldPosition = float4(input.position, 1.0f);

    output.position = mul(worldPosition, view);
    output.position = mul(output.position, projection);
    output.color = input.color;

    return output;
}

float4 PSMain(PSInput input) : SV_TARGET
{
    return input.color;
}
