/* ms-gltf for Cabin: writes SchemaJson.h, the glTF schemas of
 * GLTFSDK/schema that GLTFSDK/Source/Schema.cpp includes, in the form
 * upstream's GLTFSDK/GenerateSchemaJsonHeader.ps1 generates it, and a copy of
 * Schema.cpp beside it.  The target compiles that copy, which finds the header
 * in its own directory: an include-dir line would export the header, which
 * upstream keeps private. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>

/* The *.json files of GLTFSDK/schema. */
static const char *const schemas[] = {
    "accessor.schema.json",
    "accessor.sparse.indices.schema.json",
    "accessor.sparse.schema.json",
    "accessor.sparse.values.schema.json",
    "animation.channel.schema.json",
    "animation.channel.target.schema.json",
    "animation.sampler.schema.json",
    "animation.schema.json",
    "asset.schema.json",
    "buffer.schema.json",
    "bufferView.schema.json",
    "camera.orthographic.schema.json",
    "camera.perspective.schema.json",
    "camera.schema.json",
    "extension.schema.json",
    "extras.schema.json",
    "glTF.schema.json",
    "glTFChildOfRootProperty.schema.json",
    "glTFid.schema.json",
    "glTFProperty.schema.json",
    "image.schema.json",
    "material.normalTextureInfo.schema.json",
    "material.occlusionTextureInfo.schema.json",
    "material.pbrMetallicRoughness.schema.json",
    "material.schema.json",
    "mesh.primitive.schema.json",
    "mesh.schema.json",
    "node.schema.json",
    "sampler.schema.json",
    "scene.schema.json",
    "skin.schema.json",
    "texture.schema.json",
    "textureInfo.schema.json",
};
#define COUNT (sizeof schemas / sizeof *schemas)

static void fail(const char *what, const char *path) {
    fprintf(stderr, "ms-gltf: cannot %s %s\n", what, path);
    exit(1);
}

static const char *need(const char *name) {
    const char *value = getenv(name);
    if (!value || !*value) fail("read the variable", name);
    return value;
}

/* The member named after a file: its name with '.' as '_'. */
static void put_member(const char *file, FILE *header) {
    for (; *file; file++) putc(*file == '.' ? '_' : *file, header);
}

int main(void) {
    const char *root = need("CABIN_MANIFEST_DIR"), *out = need("CABIN_OUT_DIR");
    const char *result_path = need("CABIN_RESULT_FILE");
    char path[4096];
    size_t i;
    FILE *header, *in, *result;
    int c;
    snprintf(path, sizeof path, "%s/SchemaJson.h", out);
    if (!(header = fopen(path, "wb"))) fail("write", path);
    fputs("// Copyright (c) Microsoft Corporation. All rights reserved.\n"
          "// Licensed under the MIT License.\n"
          "#pragma once\n#include <string>\n#include <unordered_map>\n"
          "namespace Microsoft {\nnamespace glTF {\nclass SchemaJson {\npublic:\n",
          header);
    for (i = 0; i < COUNT; i++) {
        fputs("  static const char* const ", header);
        put_member(schemas[i], header);
        fputs(";\n", header);
    }
    fputs("  static const std::unordered_map<std::string, std::string> GLTF_SCHEMA_MAP;\n};\n",
          header);
    /* Each schema as a raw string, after a line break and with every line
     * indented by eight spaces, as the PowerShell script writes it. */
    for (i = 0; i < COUNT; i++) {
        snprintf(path, sizeof path, "%s/GLTFSDK/schema/%s", root, schemas[i]);
        if (!(in = fopen(path, "rb"))) fail("read", path);
        fputs("const char* const SchemaJson::", header);
        put_member(schemas[i], header);
        fputs(" = R\"rawstring(\n        ", header);
        while ((c = getc(in)) != EOF) {
            putc(c, header);
            if (c == '\n') fputs("        ", header);
        }
        if (ferror(in)) fail("read", path);
        fclose(in);
        fputs(")rawstring\";\n", header);
    }
    fputs("const std::unordered_map<std::string, std::string> SchemaJson::GLTF_SCHEMA_MAP = {\n",
          header);
    for (i = 0; i < COUNT; i++) {
        fprintf(header, "  { \"%s\", SchemaJson::", schemas[i]);
        put_member(schemas[i], header);
        fputs(" },\n", header);
    }
    fputs("};\n}\n}\n", header);
    if (fclose(header) != 0) fail("write", out);
    snprintf(path, sizeof path, "%s/GLTFSDK/Source/Schema.cpp", root);
    if (!(in = fopen(path, "rb"))) fail("read", path);
    snprintf(path, sizeof path, "%s/Schema.cpp", out);
    if (!(header = fopen(path, "wb"))) fail("write", path);
    while ((c = getc(in)) != EOF) putc(c, header);
    if (ferror(in)) fail("read", "Schema.cpp");
    fclose(in);
    if (fclose(header) != 0) fail("write", path);
    if (!(result = fopen(result_path, "w"))) fail("write", result_path);
    fprintf(result, "source GLTFSDK %s\nrerun-if-changed %s/GLTFSDK/schema\n"
                    "rerun-if-changed %s/GLTFSDK/Source/Schema.cpp\n", path, root, root);
    return fclose(result) != 0;
}
