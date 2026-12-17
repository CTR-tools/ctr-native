#ifndef NATIVE_FXAA_H
#define NATIVE_FXAA_H

// FXAA (Timothy Lottes' FxaaPixelShader, NVIDIA's public-domain Fxaa3_11.h),
// "simple" 5-sample variant: luma range over the four diagonal neighbours,
// edge direction from the diagonal gradients, then two blended taps along it.
// It samples point-for-point like the reference implementation, so the source
// texture stays GL_NEAREST. Preserve the centre pixel's PSX STP/mask bit.
global_variable const char *ctr_fxaa_shader = "#ifdef VERTEX\n"
                                              "attribute vec2 a_position;\n"
                                              "varying vec2 v_uv;\n"
                                              "void main() {\n"
                                              "\tv_uv = a_position * 0.5 + 0.5;\n"
                                              "\tgl_Position = vec4(a_position, 0.0, 1.0);\n"
                                              "}\n"
                                              "#endif\n"
                                              "#ifdef FRAGMENT\n"
                                              "varying vec2 v_uv;\n"
                                              "uniform sampler2D s_texture;\n"
                                              "const vec3 FXAA_LUMA = vec3(0.299, 0.587, 0.114);\n"
                                              "void main() {\n"
                                              "\tvec2 uv = v_uv;\n"
                                              "\tvec2 texel = 1.0 / vec2(textureSize(s_texture, 0));\n"
                                              "\tvec4 rgbM = texture2D(s_texture, uv);\n"
                                              "\tfloat lumaNW = dot(texture2D(s_texture, uv + vec2(-1.0, -1.0) * texel).rgb, FXAA_LUMA);\n"
                                              "\tfloat lumaNE = dot(texture2D(s_texture, uv + vec2( 1.0, -1.0) * texel).rgb, FXAA_LUMA);\n"
                                              "\tfloat lumaSW = dot(texture2D(s_texture, uv + vec2(-1.0,  1.0) * texel).rgb, FXAA_LUMA);\n"
                                              "\tfloat lumaSE = dot(texture2D(s_texture, uv + vec2( 1.0,  1.0) * texel).rgb, FXAA_LUMA);\n"
                                              "\tfloat lumaM = dot(rgbM.rgb, FXAA_LUMA);\n"
                                              "\tfloat lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));\n"
                                              "\tfloat lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));\n"
                                              "\tif (lumaMax - lumaMin < max(0.0312, lumaMax * 0.125)) {\n"
                                              "\t\tfragColor = rgbM;\n"
                                              "\t\treturn;\n"
                                              "\t}\n"
                                              "\tvec2 dir;\n"
                                              "\tdir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));\n"
                                              "\tdir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));\n"
                                              "\tfloat dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.03125, 0.0078125);\n"
                                              "\tfloat rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);\n"
                                              "\tdir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * texel;\n"
                                              "\tvec4 rgbA = 0.5 * (texture2D(s_texture, uv - dir * (1.0 / 3.0 - 0.5)) + texture2D(s_texture, uv + dir * (2.0 / 3.0 - 0.5)));\n"
                                              "\tvec4 rgbB = rgbA * 0.5 + 0.25 * (texture2D(s_texture, uv - dir * 0.5) + texture2D(s_texture, uv + dir * 0.5));\n"
                                              "\tfloat lumaB = dot(rgbB.rgb, FXAA_LUMA);\n"
                                              "\tvec4 rgbOut = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;\n"
                                              "\tfragColor = vec4(rgbOut.rgb, rgbM.a);\n"
                                              "}\n"
                                              "#endif\n";

#endif
