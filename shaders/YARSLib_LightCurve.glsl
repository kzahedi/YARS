// Called by the shaders that Ogre generates, see LightCurve.h.
// "light" is what the lights give to the surface, as a part of "full". A glow
// of the surface itself is not a light and is already in the right size.

const float KNEE  = 0.7; // up to here nothing changes
const float WHITE = 2.3; // ambient light and sun together become white

void YARS_LightCurve(in vec3 glow, in float full, inout vec3 light)
{
    light = (light - glow) * full + glow;
    float range = (WHITE - KNEE) / (1.0 - KNEE);
    vec3 above = max(light - KNEE, 0.0) / (1.0 - KNEE);
    light = min(light, KNEE) + (1.0 - KNEE) * above * (1.0 + above / (range * range)) / (1.0 + above);
}
