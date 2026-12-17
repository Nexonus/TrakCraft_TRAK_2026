#version 330 core

uniform usamplerBuffer faces;
uniform vec3 faceCorners[24];
uniform float faceShade[6];
uniform float aoBrightness[4];
uniform vec2 cornerUV[4];
uniform int atlasTiles;
uniform float atlasInset;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec2 vUV;
out float vLight;

void main() {
    uvec2 packedFace = texelFetch(faces, gl_InstanceID).rg;
    uint geometry = packedFace.x;
    uint material = packedFace.y;
    vec3 blockPosition = vec3(geometry & 15u, (geometry >> 4u) & 255u, (geometry >> 12u) & 15u);
    int direction = int((geometry >> 16u) & 7u);
    // Rotating the quad's corner order selects the other diagonal without changing its winding.
    int corner = (gl_VertexID + int((geometry >> 19u) & 1u)) & 3;
    vec3 position = blockPosition + faceCorners[direction * 4 + corner];

    int tile = int(material & 255u);
    float scale = 1.0 / float(atlasTiles);
    vec2 origin = vec2(tile % atlasTiles, tile / atlasTiles) * scale + atlasInset;
    vec2 uv = cornerUV[corner];
    vUV = origin + vec2(uv.x, 1.0 - uv.y) * (scale - 2.0 * atlasInset);
    int ao = int((material >> (8u + 2u * uint(corner))) & 3u);
    vLight = faceShade[direction] * aoBrightness[ao];
    gl_Position = projection * view * model * vec4(position, 1.0);
}
