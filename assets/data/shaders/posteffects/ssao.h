/*
===============================================================================
 Copyright (c) Ole Lange Software-Dienstleistungen 
===============================================================================
*/

//#define NORMALMAP_IS_MSAA

#ifdef GLSL
#define float2 vec2
#define float3 vec3
#define float4 vec4

//#ifndef __GLSL_CG_DATA_TYPES
#define half float
#define half2 vec2
#define half3 vec3
#define half4 vec4
//#endif

#define float3x3 mat3
#define MatAccess(mat,row,col) mat[col][row]

#define mul(a,b) a * b

#define rsqrt inversesqrt
#define saturate(a) clamp(a, 0.0f, 1.0f)
#define lerp(a, b, t) mix(a, b, t)
#define NL3DTexture2D sampler2D
#define NL3DTexture2DMS sampler2DMS
//#define NL3DShadowTexture2D sampler2DShadow
#define NL3DSamplePointClampLevelZero(tex, coord) textureLod(tex, coord, 0)
#define NL3DSamplePointClampLevelZeroOffset(tex, coord, x, y, invts) textureLodOffset(tex, coord, 0, ivec2(x, y))
#define NL3DSamplePointRepeatLevelZero(tex, coord) textureLod(tex, coord, 0)
//#define NL3DSampleLinearLevelZero(tex, coord) textureLod(tex, coord, 0)
//#define NL3DSampleProjLevelZero(tex, coord) textureProjLod(tex, coord, 0)
//#define NL3DSampleShadowProjLevelZero(tex, coord) textureProjLod(tex, coord, 0)
#define NL3DSampleFetchMS(tex, coord, sample) texelFetch(tex, ivec2(coord.x, coord.y), sample)
#endif

#ifdef GLSL_4_0
#define NL3DSampleClampGather(tex, coord) textureGather(tex, coord)
#define NL3DSampleClampGatherOffset(tex, coord, x, y) textureGatherOffset(tex, coord, ivec2(x, y))
#endif

#if defined(HLSL_4_0) || defined(HLSL_4_1) 
//SamplerState LinearAndClampSampler;
SamplerState PointAndClampSampler;
SamplerState PointAndRepeatSampler;
//SamplerComparisonState ShadowSampler;
#define NL3DTexture2D Texture2D
#define NL3DTexture2DMS Texture2DMS<float4>
//#define NL3DShadowTexture2D Texture2D
#define NL3DSamplePointClampLevelZero(tex, coord) tex.SampleLevel(PointAndClampSampler, coord, 0)
#define NL3DSamplePointClampLevelZeroOffset(tex, coord, x, y, invts) tex.SampleLevel(PointAndClampSampler, coord, 0, int2(x, y))
#define NL3DSamplePointRepeatLevelZero(tex, coord) tex.SampleLevel(PointAndRepeatSampler, coord, 0)
//#define NL3DSampleLinearLevelZero(tex, coord) tex.SampleLevel(LinearAndClampSampler, coord, 0)
//#define NL3DSampleProjLevelZero(tex, coord) tex.SampleLevel(LinearAndClampSampler, coord.xy / coord.w, 0)
//#define NL3DSampleShadowProjLevelZero(tex, coord) tex.SampleCmpLevelZero(ShadowSampler, coord.xy / coord.w, coord.z / coord.w)
#define NL3DSampleFetchMS(tex, coord, sample) tex.Load(int2(coord.x, coord.y), sample)

#ifdef HLSL_4_1
SamplerState LinearAndClampSampler;
#define NL3DSampleClampGather(tex, coord) tex.Gather(LinearAndClampSampler, coord)
#define NL3DSampleClampGatherOffset(tex, coord, x, y) tex.Gather(LinearAndClampSampler, coord, int2(x, y))
#endif

#define MatAccess(mat,row,col) mat._m##row##col

#endif

#ifdef HLSL_3_0
#define NL3DTexture2D sampler2D
//#define NL3DShadowTexture2D sampler2D
#define NL3DSamplePointClampLevelZero(tex, coord) tex2Dlod(tex, float4(coord, 0.0, 0.0))
#define NL3DSamplePointClampLevelZeroOffset(tex, coord, offsx, offsy, invts) tex2Dlod(tex, float4(coord.x + invts.x * (offsx), coord.y + invts.y * (offsy), 0.0, 0.0)) 
#define NL3DSamplePointRepeatLevelZero(tex, coord) tex2Dlod(tex, float4(coord, 0.0, 0.0))
//#define NL3DSampleLinearLevelZero(tex, coord) tex2Dlod(tex, float4(coord, 0.0, 0.0))
//#define NL3DSampleProjLevelZero(tex, coord) tex2Dlod(tex, float4(coord.xy / coord.w, 0.0, 0.0))
//#define NL3DSampleShadowProjLevelZero(tex, coord) tex2Dlod(tex, float4(coord.xyz / coord.w, 0.0)).x

#define MatAccess(mat,row,col) mat._m##row##col

#endif


#ifndef COMPILE_PS_ONLY

#ifdef SSAO_SHADER

void genVertexVS(float4 posIn, out float4 svPosition, float2 tcIn, out float2 tcOut0, out float2 tcOut1, float2 texSize)
{
  svPosition = posIn;
  tcOut0 = tcIn;
  tcOut1 = tcIn * texSize / float(N_ROTATING_DISC_TEX_SIZE) + float2(0.5 / float(N_ROTATING_DISC_TEX_SIZE), 0.5 / float(N_ROTATING_DISC_TEX_SIZE));
}

#endif

#ifdef BLUR_SHADER

void genVertexBlurVS(float4 posIn, out float4 svPosition, float2 tcIn, out float2 tcOut0)
{
  svPosition = posIn;
  tcOut0 = tcIn;
}

#endif

#endif

#ifndef COMPILE_VS_ONLY

#define USE_REFLECT_TRICK
#define DISCARD_AT_DEPTH 30000.0

#ifdef USE_REFLECT_TRICK
float3 reflectVector( float3 i,  float3 n ) 
{ 
  return i - 2 * dot(i, n) * n;
}
#endif

#ifdef SSAO_SHADER

float4 computeCrySSAO_PS(NL3DTexture2D sRotSampler4x4, NL3DTexture2D sSceneDepthSampler, float2 screenTC, float2 rotationTC, float farClipDist)
{
  // get rotation vector, rotation is tiled every 4 screen pixels
  float3 vRotation = NL3DSamplePointRepeatLevelZero(sRotSampler4x4, rotationTC).rgb * 2 - 1;
  
#ifndef USE_REFLECT_TRICK  
  // create rotation matrix from rotation vector
  float3x3 rotMat;
  float h = 1 / (1 + vRotation.z);
  MatAccess(rotMat, 0,0) =  h * vRotation.y * vRotation.y + vRotation.z;
  MatAccess(rotMat, 0,1) = -h * vRotation.y * vRotation.x;
  MatAccess(rotMat, 0,2) = -vRotation.x;
  
  MatAccess(rotMat, 1,0) = -h*vRotation.y*vRotation.x;
  MatAccess(rotMat, 1,1) =  h*vRotation.x*vRotation.x+vRotation.z;
  MatAccess(rotMat, 1,2) = -vRotation.y;
  
  MatAccess(rotMat, 2,0) =  vRotation.x;
  MatAccess(rotMat, 2,1) =  vRotation.y;
  MatAccess(rotMat, 2,2) =  vRotation.z;
#endif
  
  // get depth of current pixel and convert into meters
  float fScreenDepthP = NL3DSamplePointClampLevelZero(sSceneDepthSampler, screenTC).r * farClipDist;

#ifdef DISCARD_AT_DEPTH
  if (fScreenDepthP > DISCARD_AT_DEPTH)
  {
    discard;
  }
#endif
  
  // parameters affecting offset points number and distribution
  const int nSamplesNum = 8*3; // may be 8, 16 or 24
  
  float offsetScale = 0.01f;
  const float offsetScaleStep = 1 + 2.4/nSamplesNum;
  
  float Accessibility = 0;
  
  // sample area and accumulate accessibility
  for (int i = 0; i < (nSamplesNum/8); i++)
  {    
    for (int x=-1; x<=1; x+=2)
    {
      for (int y=-1; y<=1; y+=2)
      {
        for (int z=-1; z<=1; z+=2)
        {
          // generate offset vector (this code line is executed only
          // at shader compile stage)
          
          // here we use cube corners and give it different lengths
          float3 vOffset = normalize(float3(x,y,z)) * (offsetScale *= offsetScaleStep);
    
#ifdef USE_REFLECT_TRICK
          float3 vRotatedOffset = reflectVector(vOffset, vRotation);
#else
          // rotate offset vector by rotation matrix
          float3 vRotatedOffset = mul(vOffset, rotMat);
#endif          
                    
          // get center pixel 3d coordinates in screen space
          float3 vSamplePos = float3(screenTC, fScreenDepthP);
          
          // shift coordinates by offset vector (range convert
          // and width depth value)
          vSamplePos += float3(vRotatedOffset.xy, vRotatedOffset.z * fScreenDepthP * 2);
          
          // read scene depth at sampling point and convert into meters
          float fScreenDepthS = NL3DSamplePointClampLevelZero(sSceneDepthSampler, vSamplePos.xy).r * farClipDist;
          
          float fRangeIsInvalid = saturate((( fScreenDepthP - fScreenDepthS) / fScreenDepthS));
          
          Accessibility += lerp(float(fScreenDepthS > vSamplePos.z), 0.5, fRangeIsInvalid);
        }
      }
    }
  }
  
  Accessibility = Accessibility / nSamplesNum;
  
  //float fVal = saturate(Accessibility*Accessibility+ Accessibility);

  float fVal = saturate(Accessibility*2);
  fVal *= fVal;

  return float4(fVal,fVal,fVal,0);
  
}

#endif

float3 reconstructViewPos(float depth, float2 screenPos, float4 pDepthScreenToPosParms[3])
{
  float3 pos = pDepthScreenToPosParms[1].xyz;
  pos.xy = screenPos * pDepthScreenToPosParms[0].xy + pos.xy;
  pos = pos * depth + pDepthScreenToPosParms[2].xyz;
  pos.xy = screenPos * pDepthScreenToPosParms[0].zw + pos.xy;
  return pos;  
}

#define KERNEL_SIZE_SSAO_PLUS 16
//#define uRadius 0.3

#ifdef SSAO_SHADER

#ifdef NORMALMAP_IS_MSAA
float4 computePlusSSAO_PS(NL3DTexture2D sRotSampler4x4, NL3DTexture2D sSceneDepthSampler, NL3DTexture2DMS sNormalSampler, const in float2 vScreenTC, const in float2 vRotKernelTC, const in float4 pDepthScreenToPosParms[3], const in float2 vScreenPos, const in float4 u_vpScaleAndBias)
#else
float4 computePlusSSAO_PS(NL3DTexture2D sRotSampler4x4, NL3DTexture2D sSceneDepthSampler, NL3DTexture2D sNormalSampler, const in float2 vScreenTC, const in float2 vRotKernelTC, const in float4 pDepthScreenToPosParms[3], const in float2 vScreenPos, const in float4 u_vpScaleAndBias)
#endif
{
  // get depth of current pixel and convert into meters
  float screenDepthP = NL3DSamplePointClampLevelZero(sSceneDepthSampler, vScreenTC).r;

#ifdef DISCARD_AT_DEPTH
  if (screenDepthP > DISCARD_AT_DEPTH)
  {
    discard;
  }
#endif

  const float viewSpaceTestRadius = 0.2;
  const float finalScreenSpaceRadius = 0.08;
  
  float invScreenDepthP = 1 / screenDepthP;
  
  float3 row0;
  float3 row1;
  float3 row2;

  float3 origin = reconstructViewPos(screenDepthP, vScreenPos, pDepthScreenToPosParms);
  
  {
    // get rotation vector, rotation is tiled every 4 screen pixels
    //float2 rotationTC = vScreenTC * pScreenSize / 4;

#ifdef COMPRESSED_NORMAL

  #ifdef NORMALMAP_IS_MSAA
    float3 normal = NL3DSampleFetchMS(sNormalSampler, vScreenPos, 0).xyz * 2.0 - 1.0;
  #else
    float3 normal = NL3DSamplePointClampLevelZero(sNormalSampler, vScreenTC).xyz * 2.0 - 1.0;
  #endif

#else
  
  #ifdef NORMALMAP_IS_MSAA
    float3 normal = NL3DSampleFetchMS(sNormalSampler, vScreenPos, 0).xyz;
  #else
    float3 normal = NL3DSamplePointClampLevelZero(sNormalSampler, vScreenTC).xyz;
  #endif

#endif

    // need to normalize, because there is some additional information encoded into the length (const lighting normals have shorter length)
    normal = normalize(normal);    
    
    float3 rvec = NL3DSamplePointRepeatLevelZero(sRotSampler4x4, vRotKernelTC).xyz * 2.0 - 1.0;
   
    // Use Gram-Schmidt process to compute orthogonal basis
    float3 tangent = normalize(rvec - normal * dot(rvec, normal));
   
    float3 bitangent = cross(normal, tangent);
  
    //float3x3 tbn = float3x3(tangent, bitangent, normal);

    row0 = float3(tangent.x, bitangent.x, normal.x);
    row1 = float3(tangent.y, bitangent.y, normal.y);
    row2 = float3(tangent.z, bitangent.z, normal.z);
  }
  
  float occlusion = 0.0;
    
  for (int i = 0; i < KERNEL_SIZE_SSAO_PLUS; i++) 
  {
    // get sample position:
    
#ifndef USE_UNIFORM_KERNEL_HACK
#error not defined
#endif
    
 #ifdef USE_UNIFORM_KERNEL_HACK   
    float4 kern = u_kernel[i];
 #else
    // do not use the array as a function parameter...
    // This line makes the shader extremly slow on Mac 10.9.5 MacBookPro 4.1
    // Seems like indexing into an array of a function parameter does not seem to work, and it will be compiled into a large switch
    float4 kern = uSampleKernel[i];
 #endif   
    
    float3 samp;

    samp.x = dot(row0, kern.xyz);
    samp.y = dot(row1, kern.xyz);
    samp.z = dot(row2, kern.xyz);
  
    // project sample position:
    float4 offsetIn = float4(samp * viewSpaceTestRadius + origin, 1.0);
    float2 offset;
    float offsetW;
    
#if 1
    offset.x = dot(u_projMatrix[0], offsetIn);
    offset.y = dot(u_projMatrix[1], offsetIn);
    offsetW = dot(u_projMatrix[3], offsetIn);
#else
    offset.x = dot(uProjectionMat[0], offsetIn);
    offset.y = dot(uProjectionMat[1], offsetIn);
    offsetW = dot(uProjectionMat[3], offsetIn);
#endif
    
    offset /= offsetW;

    offset = u_vpScaleAndBias.xy * offset + u_vpScaleAndBias.zw;

    offset = offset - vScreenTC;

    //float reprojLen = length(reproj);   
    //float fLenFactor = finalScreenSpaceRadius * kern.w / reprojLen;
    
    float fLenFactor = finalScreenSpaceRadius * kern.w * rsqrt(dot(offset,offset));

    offset = offset * fLenFactor + vScreenTC;
    float finalSampleZ = (samp.z * viewSpaceTestRadius) * fLenFactor + origin.z;
 
    

    // get sample depth:
    float sampleDepth = NL3DSamplePointClampLevelZero(sSceneDepthSampler, offset).r;
  
    // range check & accumulate:
    //float rangeCheck = abs(screenDepthP - sampleDepth) <= uRadius ? 1.0 : 0.0;
    
    float rangeCheck = 1 - saturate((( screenDepthP - sampleDepth) * invScreenDepthP));
        
    occlusion += float(sampleDepth <= -finalSampleZ) * rangeCheck;    
  }  
  
  float Accessibility = 1 - occlusion * (1.0/ KERNEL_SIZE_SSAO_PLUS);
  
  float fVal = saturate(Accessibility);

  if (fVal > 0)
  {
    fVal = pow(fVal, 1.7);
  }
  
  return float4(fVal,fVal,fVal,fVal);
}

#endif

#ifdef BLUR_SHADER

float4 genBlurMapPS(NL3DTexture2D sAOMapSampler, NL3DTexture2D sSceneDepthSampler, float2 tcIn0, float2 invTexSize)
{
  float sumAO;

  float4 localDVec;
  
  float4 otherDVec;
  float4 otherAOVec;
  
  float4 rangeIsValidVec;

  float fValidSum;

  const float fRangeErrorFactor = 25.0; //.8f;
  
  localDVec  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 0, 0, invTexSize).xxxx;

#ifdef DISCARD_AT_DEPTH
  if (localDVec.x > DISCARD_AT_DEPTH)
  {
    discard;
  }
#endif

  float fFactor = fRangeErrorFactor / localDVec.x;

  const float4 one4f = float4(1,1,1,1);

#if defined(NL3DSampleClampGather) || defined(NL3DSampleClampGatherOffset)

  sumAO = 0;
  fValidSum = 0;
  
  float4 validSumVec4;

  /////

#ifdef NL3DSampleClampGatherOffset

  // tcIn0 should be a texture coordinate located at texel centers, 
  // for gathering, we want coordinates at texel boundaries
  float2 tc = tcIn0 - 0.5 * invTexSize;
  //float2 tc = tcIn0 + 0.5 * invTexSize;
  //float2 tc = tcIn0;

  otherDVec = NL3DSampleClampGatherOffset(sSceneDepthSampler, tc, -1, -1);
  otherAOVec = NL3DSampleClampGatherOffset(sAOMapSampler, tc, -1, -1);

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 = rangeIsValidVec;

  /////

  otherDVec = NL3DSampleClampGatherOffset(sSceneDepthSampler, tc, 1, -1);
  otherAOVec = NL3DSampleClampGatherOffset(sAOMapSampler, tc, 1, -1);

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 += rangeIsValidVec;


  /////

  otherDVec = NL3DSampleClampGatherOffset(sSceneDepthSampler, tc, 1, 1);
  otherAOVec = NL3DSampleClampGatherOffset(sAOMapSampler, tc, 1, 1);

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 += rangeIsValidVec;

  /////

  otherDVec = NL3DSampleClampGatherOffset(sSceneDepthSampler, tc, -1, 1);
  otherAOVec = NL3DSampleClampGatherOffset(sAOMapSampler, tc, -1, 1);

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 += rangeIsValidVec;

  /////
  
  fValidSum = validSumVec4.x + validSumVec4.y + validSumVec4.z + validSumVec4.w;
  
#else
  
  otherDVec = NL3DSampleClampGather(sSceneDepthSampler, tcIn0 - 0.5 * invTexSize);
  otherAOVec = NL3DSampleClampGather(sAOMapSampler, tcIn0 - 0.5 * invTexSize);

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 = rangeIsValidVec;

  /////

  otherDVec = NL3DSampleClampGather(sSceneDepthSampler, tcIn0 + float2(1.5 * invTexSize.x, -0.5*invTexSize.y));
  otherAOVec = NL3DSampleClampGather(sAOMapSampler, tcIn0 + float2(1.5 * invTexSize.x, -0.5*invTexSize.y));

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 += rangeIsValidVec;


  /////

  otherDVec = NL3DSampleClampGather(sSceneDepthSampler, tcIn0 + float2(1.5 * invTexSize.x, 1.5*invTexSize.y));
  otherAOVec = NL3DSampleClampGather(sAOMapSampler, tcIn0 + float2(1.5 * invTexSize.x, 1.5*invTexSize.y));

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 += rangeIsValidVec;

  /////

  otherDVec = NL3DSampleClampGather(sSceneDepthSampler, tcIn0 + float2(-0.5 * invTexSize.x, 1.5*invTexSize.y));
  otherAOVec = NL3DSampleClampGather(sAOMapSampler, tcIn0 + float2(-0.5 * invTexSize.x, 1.5*invTexSize.y));

  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  validSumVec4 += rangeIsValidVec;
  
  fValidSum = validSumVec4.x + validSumVec4.y + validSumVec4.z + validSumVec4.w;
#endif  
  

#else
  sumAO = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 0, 0, invTexSize).x;
  fValidSum = 1;
  
  /////

  otherDVec.x  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, -1, -1, invTexSize).x;
  otherDVec.y  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 0, -1, invTexSize).x;
  otherDVec.z  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 1, -1, invTexSize).x;
  otherDVec.w  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 2, -1, invTexSize).x;

  otherAOVec.x = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, -1, -1, invTexSize).x;
  otherAOVec.y = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 0, -1, invTexSize).x;
  otherAOVec.z = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 1, -1, invTexSize).x;
  otherAOVec.w = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 2, -1, invTexSize).x;
  
  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  fValidSum += rangeIsValidVec.x + rangeIsValidVec.y + rangeIsValidVec.z + rangeIsValidVec.w;
  
  /////
  
  otherDVec.x  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, -1, 0, invTexSize).x;
  otherDVec.y  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 1, 0, invTexSize).x;
  otherDVec.z  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 2, 0, invTexSize).x;

  otherAOVec.x = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, -1, 0, invTexSize).x;
  otherAOVec.y = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 1, 0, invTexSize).x;  
  otherAOVec.z = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 2, 0, invTexSize).x;
  
  rangeIsValidVec.xyz = one4f.xyz - saturate(fFactor * abs(otherDVec.xyz - localDVec.xyz));
       
  sumAO += dot(rangeIsValidVec.xyz, otherAOVec.xyz);
  fValidSum += rangeIsValidVec.x + rangeIsValidVec.y + rangeIsValidVec.z;
  
  /////
  
  otherDVec.x  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, -1, 1, invTexSize).x;
  otherDVec.y  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 0, 1, invTexSize).x;
  otherDVec.z  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 1, 1, invTexSize).x;
  otherDVec.w  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 2, 1, invTexSize).x;

  otherAOVec.x = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, -1, 1, invTexSize).x;
  otherAOVec.y = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 0, 1, invTexSize).x;
  otherAOVec.z = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 1, 1, invTexSize).x;
  otherAOVec.w = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 2, 1, invTexSize).x;
  
  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  fValidSum += rangeIsValidVec.x + rangeIsValidVec.y + rangeIsValidVec.z + rangeIsValidVec.w;

  /////
  
  otherDVec.x  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, -1, 2, invTexSize).x;
  otherDVec.y  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 0, 2, invTexSize).x;
  otherDVec.z  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 1, 2, invTexSize).x;
  otherDVec.w  = NL3DSamplePointClampLevelZeroOffset(sSceneDepthSampler, tcIn0, 2, 2, invTexSize).x;
  
  
  otherAOVec.x = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, -1, 2, invTexSize).x;    
  otherAOVec.y = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 0, 2, invTexSize).x;
  otherAOVec.z = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 1, 2, invTexSize).x;
  otherAOVec.w = NL3DSamplePointClampLevelZeroOffset(sAOMapSampler, tcIn0, 2, 2, invTexSize).x;
    
  rangeIsValidVec = one4f - saturate(fFactor * abs(otherDVec - localDVec));
       
  sumAO += dot(rangeIsValidVec, otherAOVec);
  fValidSum += rangeIsValidVec.x + rangeIsValidVec.y + rangeIsValidVec.z + rangeIsValidVec.w;
#endif

  /////
  
  float result = sumAO / fValidSum;

  return float4(result, result, result, 0);
}

#endif

// COMPILE_VS_ONLY
#endif
