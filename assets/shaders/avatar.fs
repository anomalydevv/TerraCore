#version 330

in vec3 normal;
uniform vec3 lowTint;
in vec3 toCamera;
uniform vec4 colDiffuse;
in float altitude;
uniform vec3 localTint;
out vec4 finalColor;

void main()
{
    vec3 n = normalize(normal);
    vec3 eye = normalize(toCamera);
    vec3 key = normalize(vec3(-0.65, 0.87, 0.42));
    float light = smoothstep(-0.48, 0.94, dot(n, key));
    float sky = n.y * 0.5 + 0.5;
    float edge = pow(1.0 - max(0.0, dot(eye, n)), 3.0);
    float shine = pow(max(0.0, dot(n, normalize(key + eye))), 24.0);

    vec3 diffuse = mix(vec3(0.27, 0.29, 0.39), vec3(0.52, 0.57, 0.68), sky);
    vec3 color = colDiffuse.rgb * (diffuse + light * vec3(0.45, 0.40, 0.34));
    color += vec3(1.0, 0.96, 0.9) * (0.032 * shine + 0.26 * edge * sky);
    color *= 0.59 + 0.41 * smoothstep(0.0, 0.14, altitude);
    finalColor = vec4(mix(lowTint,localTint,smoothstep(.1,.65,altitude))*pow(max(color, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
}
