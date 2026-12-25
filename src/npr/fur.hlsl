// One definition for the constant buffer and the offline rasterizer.
// Every row packs to 16 bytes in both languages.
struct Fur {
    float3 base; float pattern;    // see Pattern in breeds.hpp
    float3 mark; float strength;   // stripes, points, or the first patch colour
    float3 patches; float face;    // third colour. White face: 0 none, 1 muzzle, 2 blaze
    float3 leftLight; float chest; // 0 none, 1 bib, 2 bib and belly
    float3 leftDark; float sock;   // height of the white sock above the floor
    float3 rightLight; float tip;  // tail station where the white tip starts
    float3 rightDark; float nose;  // 0 pink, 1 dark
};
