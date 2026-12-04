#pragma once

#include <GLES3/gl3.h>
#include <string>

namespace hz {

class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram() { destroy(); }

    bool compile(const char* vsSrc, const char* fsSrc, const char* debugName);
    void destroy();
    void use() const { glUseProgram(program_); }
    GLuint id() const { return program_; }
    GLint uniform(const char* name) const { return glGetUniformLocation(program_, name); }

private:
    GLuint program_ = 0;
};

// Built-in ES 3.00 shaders for Hordas Zombis
namespace Shaders {
    extern const char* INSTANCED_ENTITY_VS;
    extern const char* INSTANCED_ENTITY_FS;
    extern const char* ROAD_ENV_VS;
    extern const char* ROAD_ENV_FS;
    extern const char* GATE_FIELD_VS;
    extern const char* GATE_FIELD_FS;
    extern const char* PARTICLE_VS;
    extern const char* PARTICLE_FS;
    extern const char* SKY_VS;
    extern const char* SKY_FS;
    extern const char* SHADOW_VS;
    extern const char* SHADOW_FS;
}

} // namespace hz
