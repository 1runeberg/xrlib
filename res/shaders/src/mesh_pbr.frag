// Copyright 2024-26 Rune Berg (http://runeberg.io | https://github.com/1runeberg)
// Licensed under Apache 2.0 (https://www.apache.org/licenses/LICENSE-2.0)
// SPDX-License-Identifier: Apache-2.0
#version 450
#include "pbr_types.glsl"
#include "tonemaps.glsl"
#define PI 3.14159265359
layout(set=0,binding=1) uniform sampler2D baseColorMap;
layout(set=0,binding=2) uniform sampler2D metallicRoughnessMap;
layout(set=0,binding=3) uniform sampler2D normalMap;
layout(set=0,binding=4) uniform sampler2D emissiveMap;
layout(set=0,binding=5) uniform sampler2D occlusionMap;
layout(set=1,binding=1) uniform samplerCube diffuseEnvironment;
layout(set=1,binding=2) uniform samplerCube specularEnvironment;
layout(set=1,binding=3) uniform sampler2D environmentBRDF;
layout(location=0) in vec3 inWorldPos;
layout(location=1) in vec2 inUV;
layout(location=2) in MP vec3 inNormal;
layout(location=3) in MP vec3 inTangent;
layout(location=4) in MP vec3 inBitangent;
layout(location=5) in MP vec3 inViewDirection;
layout(location=6) in MP vec4 inColor;
layout(location=7) in vec2 inUV1;
layout(location=0) out MP vec4 outColor;

MP vec3 safeNormalize(MP vec3 value) { return value * inversesqrt(max(dot(value,value),MP_TINY)); }
vec2 textureUV(uint flag) { return (material.textureFlags & (flag << 8)) != 0u ? inUV1 : inUV; }
MP vec3 srgbToLinear(MP vec3 value) {
    return mix(pow((value+0.055)/1.055,vec3(2.4)),value/12.92,lessThanEqual(value,vec3(0.04045)));
}
MP vec3 fresnelSchlick(MP float cosine, MP vec3 F0) {
    MP float x = 1.0-clamp(cosine,0.0,1.0);
    MP float x2 = x*x;
    return F0 + (1.0-F0)*(x2*x2*x);
}

// GGX adapted from Google Filament's D_GGX (Apache-2.0). The cross product preserves precision near the specular peak
// https://github.com/google/filament/blob/863e7d72420e99f4efbed8cafa6a343f3407018d/shaders/src/surface_brdf.fs
MP float distributionGGX(MP float NoH, MP float oneMinusNoHSquared, MP float alpha) {
    MP float a = NoH*alpha;
    MP float k = alpha/(oneMinusNoHSquared+a*a);
    return min(k*k*(1.0/PI),MP_MAX);
}

// Height-correlated Smith visibility, including the 1/(4 NoV NoL) term
MP float visibilitySmith(MP float NoV, MP float NoL, MP float alphaSquared) {
    MP float v = NoL*sqrt(NoV*NoV*(1.0-alphaSquared)+alphaSquared);
    MP float l = NoV*sqrt(NoL*NoL*(1.0-alphaSquared)+alphaSquared);
    return min(0.5/max(v+l,MP_TINY),MP_MAX);
}
MP vec3 directLight(MP vec3 N, MP vec3 V, MP float NoV, MP vec3 L, MP vec3 radiance,
                    MP vec3 baseColor, MP vec3 F0, MP float metallic, MP float alpha, uint mode) {
    MP float NoL = max(dot(N,L),0.0);
    if (NoL <= 0.0 || NoV <= 0.0) return vec3(0);
    MP vec3 H = safeNormalize(V+L);
    if (mode == 1u) {
        MP float specular = pow(max(dot(N,H),0.0),32.0);
        return (baseColor*NoL+vec3(specular*0.5))*radiance;
    }
    MP vec3 F = fresnelSchlick(max(dot(V,H),0.0),F0);
    MP vec3 NxH = cross(N,H);
    MP float D = distributionGGX(max(dot(N,H),0.0),dot(NxH,NxH),alpha);
    MP float visibility = visibilitySmith(NoV,NoL,alpha*alpha);
    MP vec3 diffuse = (1.0-F)*(1.0-metallic)*baseColor/PI;
    return (diffuse+min(D*visibility,MP_MAX)*F)*radiance*NoL;
}
MP float distanceAttenuation(float distanceSquared, float range) {
    MP float attenuation = 1.0/max(distanceSquared,1e-4);
    if (range > 0.0) {
        MP float ratio = distanceSquared/(range*range);
        MP float cutoff = clamp(1.0-ratio*ratio,0.0,1.0);
        attenuation *= cutoff*cutoff;
    }
    return attenuation;
}
MP vec3 surfaceNormal(MP vec3 V) {
    MP vec3 N = safeNormalize(inNormal);
    MP float faceSign = gl_FrontFacing ? 1.0 : -1.0;
    if (dot(N,N) < 0.5) {
        N = safeNormalize(cross(dFdx(inWorldPos),dFdy(inWorldPos)));
        if (dot(N,V)*faceSign<0.0) N = -N;
    }
    if ((material.textureFlags & TEXTURE_NORMAL_BIT) == 0u) return N*faceSign;
    vec2 uv = textureUV(TEXTURE_NORMAL_BIT);
    MP vec3 sampled = texture(normalMap,uv).xyz*2.0-1.0;
    sampled.xy *= material.normalScale;
    MP vec3 T = inTangent - N*dot(N,inTangent);
    MP vec3 B = inBitangent;

    // Missing tangents and UV1 normal maps need a frame from the selected UVs
    if (dot(T,T)<MP_TINY || dot(B,B)<MP_TINY || (material.textureFlags & (TEXTURE_NORMAL_BIT << 8)) != 0u) {
        vec3 p1=dFdx(inWorldPos), p2=dFdy(inWorldPos);
        vec2 t1=dFdx(uv), t2=dFdy(uv);
        float determinant=t1.x*t2.y-t1.y*t2.x;
        if (abs(determinant)<1e-10) return N*faceSign;
        T=(p1*t2.y-p2*t1.y)/determinant;
        B=(p2*t1.x-p1*t2.x)/determinant;
        T-=N*dot(N,T);
    }
    T=safeNormalize(T);
    B=safeNormalize(cross(N,T))*(dot(cross(N,T),B)<0.0 ? -1.0 : 1.0);
    return safeNormalize(mat3(T,B,N)*sampled)*faceSign;
}

#ifdef XRVK_SPECULAR_AA

// Geometric specular antialiasing based on Tokuyoshi and Kaplanyan (2019)
// https://doi.org/10.1145/3306131.3317026
MP float filteredAlphaSquared(MP vec3 N, MP float alphaSquared) {
    MP vec3 dx=dFdx(N), dy=dFdy(N);
    MP float kernel=min(0.15915494*(dot(dx,dx)+dot(dy,dy)),0.18);
    return clamp(alphaSquared+kernel,0.0,1.0);
}
#endif

MP vec3 displayColor(MP vec3 linearColor) {
    uint op = scene.tonemapping.tonemap & 15u;
    MP vec3 color=max(linearColor,vec3(0))*max(scene.tonemapping.exposure,0.0);
    TonemapParams params=TonemapParams(1.0,scene.tonemapping.gamma);
    if (op==1u) color=tonemapReinhard(color,params);
    else if (op==2u) color=tonemapACES(color,params);
    else if (op==3u) color=tonemapKHRNeutral(color,params);
    else if (op==4u) color=tonemapUncharted2(color,params);
    MP float luminance=dot(color,vec3(0.2126,0.7152,0.0722));
    color=mix(vec3(luminance),color,max(scene.tonemapping.saturation,0.0));
    color=max((color-0.18)*max(scene.tonemapping.contrast,0.0)+0.18,vec3(0));

    // SRGB render targets encode once in hardware. Gamma remains available for UNORM targets
    return scene.outputSRGB!=0u ? color : gammaCorrect(color,scene.tonemapping.gamma);
}

#ifdef XRVK_NO_REFLECTIONS

// Environment BRDF adapted from Brian Karis' EnvBRDFApprox (Epic Games, 2014)
// https://www.unrealengine.com/en-US/blog/physically-based-shading-on-mobile
MP vec2 environmentBRDFApprox(MP float NoV, MP float roughness) {
    MP vec4 r=roughness*vec4(-1.0,-0.0275,-0.572,0.022)+vec4(1.0,0.0425,1.04,-0.04);
    MP float a004=min(r.x*r.x,exp2(-9.28*NoV))*r.x+r.y;
    return vec2(-1.04,1.04)*a004+r.zw;
}
#endif

MP vec3 environmentDirection(MP vec3 direction) {
    float c=cos(scene.environmentRotation), s=sin(scene.environmentRotation);
    return vec3(c*direction.x-s*direction.z,direction.y,s*direction.x+c*direction.z);
}
void main() {
    uint flags=material.textureFlags;
    uint mode=(scene.tonemapping.tonemap >> 4)&15u;
    uint alphaMode=(flags >> 24)&3u;
    MP vec4 base=material.baseColorFactor*inColor;
    if ((flags & TEXTURE_BASE_COLOR_BIT)!=0u) {
        MP vec4 sampled=texture(baseColorMap,textureUV(TEXTURE_BASE_COLOR_BIT));
        if ((flags & TEXTURE_BASE_COLOR_SRGB_BIT)==0u) sampled.rgb=srgbToLinear(sampled.rgb);
        base*=sampled;
    }

    // XRVK_NO_ALPHA_MASK draws masked materials solid so the shader can retain early depth rejection
#ifndef XRVK_NO_ALPHA_MASK
    if (alphaMode==1u && base.a<material.alphaCutoff) discard;
#endif
    if (alphaMode!=2u) base.a=1.0;
    if (mode==0u) { outColor=vec4(displayColor(base.rgb),base.a); return; }
    MP vec3 V=safeNormalize(inViewDirection);
    MP vec3 N=surfaceNormal(V);
    MP float NoV=max(dot(N,V),0.0);
    MP float metallic=material.metallicFactor;
    MP float roughness=material.roughnessFactor;
    MP float ao=1.0;
    if (mode==2u) {
        if ((flags & TEXTURE_METALLIC_ROUGH_BIT)!=0u) {
            MP vec4 mr=texture(metallicRoughnessMap,textureUV(TEXTURE_METALLIC_ROUGH_BIT));
            metallic*=mr.b; roughness*=mr.g;
        }
        if ((flags & TEXTURE_OCCLUSION_BIT)!=0u)
            ao=mix(1.0,texture(occlusionMap,textureUV(TEXTURE_OCCLUSION_BIT)).r,clamp(material.occlusionStrength,0.0,1.0));
    } else metallic=0.0;
    metallic=clamp(metallic,0.0,1.0);
    roughness=clamp(roughness,0.0,1.0);
    MP float alpha=max(roughness,0.045);
    alpha*=alpha;
#ifdef XRVK_SPECULAR_AA
    alpha=sqrt(filteredAlphaSquared(N,alpha*alpha));
    roughness=sqrt(alpha);
#endif
    MP vec3 F0=mix(vec3(0.04),base.rgb,metallic);
    MP vec3 color=directLight(N,V,NoV,safeNormalize(-scene.mainLight.direction),scene.mainLight.color*scene.mainLight.intensity,base.rgb,F0,metallic,alpha,mode);
    for (uint i=0u;i<min(scene.activePointLights,uint(MAX_POINT_LIGHTS));++i) {
        vec3 delta=scene.pointLights[i].position-inWorldPos;
        float d2=dot(delta,delta);
        MP vec3 radiance=scene.pointLights[i].color*scene.pointLights[i].intensity*distanceAttenuation(d2,scene.pointLights[i].range);
        color+=directLight(N,V,NoV,safeNormalize(delta),radiance,base.rgb,F0,metallic,alpha,mode);
    }
    for (uint i=0u;i<min(scene.activeSpotLights,uint(MAX_SPOTLIGHTS));++i) {
        vec3 delta=scene.spotLights[i].position-inWorldPos;
        float d2=dot(delta,delta);
        MP vec3 L=safeNormalize(delta);
        MP float cosine=dot(L,safeNormalize(-scene.spotLights[i].direction));
        MP float inner=scene.spotLights[i].innerCone, outer=scene.spotLights[i].outerCone;
        MP float cone=inner>outer ? clamp((cosine-outer)/(inner-outer),0.0,1.0) : step(outer,cosine);
        if (cone<=0.0) continue;
        MP vec3 radiance=scene.spotLights[i].color*scene.spotLights[i].intensity*cone*cone*distanceAttenuation(d2,scene.spotLights[i].range);
        color+=directLight(N,V,NoV,L,radiance,base.rgb,F0,metallic,alpha,mode);
    }

    // Constant ambient remains available independently of environment lighting
    MP vec3 diffuseWeight=mode==2u ? (1.0-fresnelSchlick(NoV,F0))*(1.0-metallic) : vec3(1);
    color+=diffuseWeight*base.rgb*scene.ambientColor*scene.ambientIntensity*ao/PI;
    if (mode==2u && scene.environmentIntensity>0.0) {
        MP vec3 irradiance=texture(diffuseEnvironment,environmentDirection(N)).rgb;
#ifdef XRVK_NO_REFLECTIONS
        MP vec3 radiance=irradiance;
        MP vec2 brdf=environmentBRDFApprox(NoV,roughness);
#else
        MP vec3 reflection=environmentDirection(reflect(-V,N));
        MP vec3 radiance=textureLod(specularEnvironment,reflection,roughness*scene.environmentMaxLod).rgb;
        MP vec2 brdf=texture(environmentBRDF,vec2(NoV,roughness)).rg;
#endif
        MP vec3 specularWeight=F0*brdf.x+brdf.y;
        MP vec3 diffuseIBL=(1.0-specularWeight)*(1.0-metallic)*base.rgb*irradiance;
        color+=(diffuseIBL+radiance*specularWeight)*scene.environmentIntensity*ao;
    }
    MP vec3 emissive=material.emissiveFactor.rgb;
    if ((flags & TEXTURE_EMISSIVE_BIT)!=0u) {
        MP vec3 sampled=texture(emissiveMap,textureUV(TEXTURE_EMISSIVE_BIT)).rgb;
        if ((flags & TEXTURE_EMISSIVE_SRGB_BIT)==0u) sampled=srgbToLinear(sampled);
        emissive*=sampled;
    }
    outColor=vec4(displayColor(color+emissive),base.a);
}
