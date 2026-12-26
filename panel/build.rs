fn main() {
    println!("cargo:rerun-if-changed=panel.rc");
    println!("cargo:rerun-if-changed=../src/icons/app.ico");
    embed_resource::compile("panel.rc", embed_resource::NONE)
        .manifest_required()
        .expect("embed the settings window icon");
}
