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
        &manifest.join("game_profile.py"),
        &manifest.join("declarations.py"),
        &manifest.join("constants.py"),
    ] {
        println!("cargo:rerun-if-changed={}", path.display());
    }
    for variable in ["HOMM3_PYTHON", "BINDGEN_EXTRA_CLANG_ARGS"] {
        println!("cargo:rerun-if-env-changed={variable}");
    }
    let source = output.join("export.cpp");
    let extracted = Command::new(env::var_os("HOMM3_PYTHON").unwrap_or_else(|| "python3".into()))
        .arg(&extractor)
        .arg(&template)
        .arg(&source)
        // The extractor runs from the source tree; keep bytecode out of it.
        .env("PYTHONDONTWRITEBYTECODE", "1")
        .stderr(Stdio::inherit())
        .output()
        .expect("run Clang source extraction (requires the Nix shell's Python with Clang)");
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

/// A regular expression matching exactly `text`.
fn literal_pattern(text: &str) -> String {
    let mut pattern = String::with_capacity(text.len());
    for character in text.chars() {
        if "\\.+*?()|[]{}^$#&-~".contains(character) {
            pattern.push('\\');
        }
        pattern.push(character);
    }
    pattern
}

fn main() {
    let manifest = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let output = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let source = extract_sources(&manifest, &output);
    let wrapper = output.join("declarations.h");
    let root = manifest.parent().unwrap().parent().unwrap();
    println!(
        "cargo:rerun-if-changed={}",
        root.join("locales/messages.def").display()
    );

    // C enums stay integers at the untrusted boundary. No rustified enum can
    // accidentally turn an unknown input discriminant into undefined behavior.
    // The extracted header holds only the boundary, so all of it is bound.
    let bindings = bindgen::Builder::default()
        .header(wrapper.to_string_lossy())
        .clang_arg(format!("-I{}", root.display()))
        .clang_args(["-x", "c++", "-std=c++17", "-DHOMM3_RMG_BINDGEN"])
        .allowlist_file(literal_pattern(&wrapper.to_string_lossy()))
        // The game's fixed-width aliases have the Rust primitives' names.
        .blocklist_type("[iu](8|16|32|64)")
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
        .include(root)
        .target(&host)
        .host(&host)
        .cargo_metadata(false)
        .get_compiler();
    let mut compile = compiler.to_command();
    if compiler.is_like_msvc() {
        compile
            .arg("/nologo")
            .arg("/EHsc")
            .arg(&source)
            .arg(format!("/Fe{}", executable.display()));
    } else {
        compile
            .arg("-std=c++17")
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
