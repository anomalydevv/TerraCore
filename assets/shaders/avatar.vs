#version 330

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexBoneIds;
in vec4 vertexBoneWeights;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 boneMatrices[48];

out vec3 normal;
out vec3 toCamera;
out float altitude;

void main()
{
    ivec4 joint = ivec4(vertexBoneIds);
    mat4 skin = boneMatrices[joint.x] * vertexBoneWeights.x
              + boneMatrices[joint.y] * vertexBoneWeights.y
              + boneMatrices[joint.z] * vertexBoneWeights.z
              + boneMatrices[joint.w] * vertexBoneWeights.w;
    vec4 position = skin * vec4(vertexPosition, 1.0);
    normal = normalize(mat3(matModel) * mat3(skin) * vertexNormal);
    toCamera = transpose(mat3(matView)) * -(matView * matModel * position).xyz;
    altitude = position.y;
    gl_Position = mvp * position;
}
