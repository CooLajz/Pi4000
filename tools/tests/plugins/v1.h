/* Do not regenerate this fixture with the SDK under test.
 * It represents a plugin copied before the simulated host upgrade.
 * SPDX-License-Identifier: MIT */
static const uint8_t original_ini[] =
    "[plugin]\n"
    "format=1\n"
    "id=org.example.lights\n"
    "name=Drive Lights\n"
    "version=0.1.0\n"
    "profile=wasm.tick.v1\n"
    "api=1.0\n"
    "[optional]\n"
    "floppy.motor=1.0\n"
    "[requires]\n"
    "drives.activity=1.0\n";

/* tick(x) = x. Echo all bits, including validity, so a change to the ABI
 * cannot be hidden by masking inside the plugin. */
static const uint8_t original_wasm[] = {
    0,97,115,109,1,0,0,0,1,6,1,96,1,127,1,127,3,2,1,0,7,8,1,4,
    116,105,99,107,0,0,10,6,1,4,0,32,0,11
};
static const m2_package original = {
    "org.example.lights", original_ini, original_wasm,
    sizeof original_ini - 1, sizeof original_wasm, 0
};

static const p4_approval original_approval = {{
    0x2a,0x19,0x88,0x3c,0x0f,0x68,0xd6,0x22,
    0x4e,0xd0,0x75,0x36,0xaf,0xe3,0xaa,0x4d,
    0xa2,0x1e,0x2c,0x63,0x36,0xce,0x2e,0xe2,
    0x1b,0xec,0x7c,0xb3,0x00,0x22,0xef,0x18
}, 3};
