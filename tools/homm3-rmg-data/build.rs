//! Generate the raw data boundary from the game's canonical declarations.
use std::{
    env, fs,
    path::{Path, PathBuf},
    process::{Command, Stdio},
};

fn extract_sources(manifest: &Path, output: &Path) -> PathBuf {
    let template = manifest.join("export.cpp.in");
    let extractor = manifest.join("extract.py");
    for path in [
        &template,
        &extractor,
        &manifest.join("declarations.py"),
        &manifest.join("constants.py"),
    ] {
        println!("cargo:rerun-if-changed={}", path.display());
    }
    for variable in ["HOMM3_PYTHON", "MSVC_DIR", "HOMM3_TOOLCHAIN"] {
        println!("cargo:rerun-if-env-changed={variable}");
    }
    let source = output.join("export.cpp");
    let extracted = Command::new(env::var_os("HOMM3_PYTHON").unwrap_or_else(|| "python3".into()))
        .arg(&extractor)
        .arg(&template)
        .arg(&source)
        .stderr(Stdio::inherit())
        .output()
        .expect("run Clang source extraction (requires the repository Python/Clang environment)");
    assert!(
        extracted.status.success(),
        "extract canonical RMG definitions"
    );
    print!(
        "{}",
        String::from_utf8(extracted.stdout).expect("UTF-8 Cargo dependency directives")
    );
    source
}

fn main() {
    let manifest = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let include = manifest.join("../../include");
    // The headers live in the original project folders under include/.
    let include_dirs: Vec<PathBuf> = ["Game", "Editor", "ResourceManager"]
        .iter()
        .map(|folder| include.join(folder))
        .collect();
    let output = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let source = extract_sources(&manifest, &output);
    let wrapper = output.join("declarations.h");

    // C enums stay integers at the untrusted boundary. No rustified enum can
    // accidentally turn an unknown input discriminant into undefined behavior.
    let bindings = bindgen::Builder::default()
        .header(wrapper.to_string_lossy())
        .clang_args(["-x", "c++", "-std=c++14", "-fms-extensions", "-DHOMM3_RMG_BINDGEN"])
        .clang_args(include_dirs.iter().map(|dir| format!("-I{}", dir.display())))
        .allowlist_type("type_map_generator|TRmgTerrain(Pattern|Transition)Entry|TGroundShape|TTransType|TTownType|ETownConstants|TTerrainType|TArtifact|ERmg.*|type_map_generator_error|type_map_water|type_monster_level|type_release_version|EMapDimension|ETileDirection|EGameResource|EGameResourceCount|TAdventureObjectType|EObjectMaskFrame|TSpellSchool|ESpellTraitFlags|EKeyColor|TSecondarySkill|type_quest_type|TSeerRewardType|EMapFormatVersion|TRoadType|TRiverType|TLineShape|EPlayerCount|THeroID|TCreatureType")
        .allowlist_type("ECreatureGenerator1TypeCount")
        .allowlist_type("EMonolithSubtypeLimits|ETerrainWaterFrames")
        .allowlist_var("RMG_.*|RANDOM_MAP_.*|TOWN_.*|ARTIFACT_.*|MAP_DIMENSION_.*|NUM_RESOURCES|SHAPE_.*|ADVENTURE_OBJECT_TRAIT_COUNT")
        .ignore_functions()
        .ignore_methods()
        .with_codegen_config(bindgen::CodegenConfig::TYPES | bindgen::CodegenConfig::VARS)
        .prepend_enum_name(false)
        .derive_debug(true)
        .derive_partialeq(true)
        .derive_eq(true)
        .layout_tests(false)
        .rust_target(bindgen::RustTarget::stable(82, 0).unwrap())
        // The generated header is an output; original inputs are tracked by extraction.
        .parse_callbacks(Box::new(
            bindgen::CargoCallbacks::new().rerun_on_header_files(false),
        ))
        .generate()
        .expect("generate RMG bindings from extracted C++ declarations");
    bindings
        .write_to_file(PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("bindings.rs"))
        .expect("write generated RMG definitions");

    // Compile and run for HOST, even when Rust itself is being cross-compiled.
    // This exports scalar values, never native struct bytes or pointer values.
    let host = env::var("HOST").unwrap();
    let executable = output.join(if host.contains("windows") {
        "export-data.exe"
    } else {
        "export-data"
    });
    let compiler = cc::Build::new()
        .cpp(true)
        .target(&host)
        .host(&host)
        .cargo_metadata(false)
        .get_compiler();
    let mut compile = compiler.to_command();
    if compiler.is_like_msvc() {
        compile
            .arg("/nologo")
            .arg("/EHsc")
            .args(
                include_dirs
                    .iter()
                    .map(|dir| format!("/I{}", dir.display())),
            )
            .arg(&source)
            .arg(format!("/Fe{}", executable.display()));
    } else {
        compile
            .arg("-std=c++11")
            .args(
                include_dirs
                    .iter()
                    .map(|dir| format!("-I{}", dir.display())),
            )
            .arg(&source)
            .arg("-o")
            .arg(&executable);
    }
    assert!(
        compile
            .current_dir(&output)
            .status()
            .expect("run C++ data exporter compiler")
            .success(),
        "compile canonical data exporter"
    );
    let generated = Command::new(executable)
        .output()
        .expect("execute canonical data exporter");
    assert!(generated.status.success(), "canonical data exporter failed");
    fs::write(output.join("tables.rs"), generated.stdout).expect("write source-derived RMG tables");
}
