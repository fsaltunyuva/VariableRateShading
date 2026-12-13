#version 330 core

uniform vec3 objectColor;
uniform vec3 lightColor;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform sampler2D texture1; // the container image, material's base color

in vec3 Normal;
in vec3 FragPos; // world space position, interpolated by the GPU
in vec2 TexCoords;

out vec4 FragColor;

float specularStrength = 0.5;

// with VRS this whole function runs ONCE per 1x1 / 2x2 / 4x4 ... block of pixels (depending on the tile's rate),
// and the result is copied to every pixel of that block. the shader itself does not know or care
void main()
{
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);

    // diffuse
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * lightColor;

    // specular
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm); // lightDir points from the fragment towards the light source, so we negate it
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
    vec3 specular = specularStrength * spec * lightColor;

    // ambient
    float ambientStrength = 0.1;
    vec3 ambient = ambientStrength * lightColor;

    vec3 result = (ambient + diffuse + specular) * objectColor;
    FragColor = texture(texture1, TexCoords) * vec4(result, 1.0);
}
