// Optional Linux launcher. The source checkout is also directly runnable.
use std::env;
use std::os::unix::process::CommandExt;
use std::path::Path;
use std::process::Command;

const APP_ID: &str = "io.github.tcballard.omarchy_whiteboard";

fn main() {
    let mut args = env::args_os().skip(1).peekable();
    let script = Path::new(env!("CARGO_MANIFEST_DIR")).join("whiteboard");
    let mut host = Command::new(script);
    if args.peek().is_some_and(|a| a == "--smoke-test") {
        host.arg("--help");
    } else {
        host.arg("--open").args(args);
    }
    let error = host.exec();
    eprintln!("{APP_ID}: cannot start the Whiteboard host: {error}");
    std::process::exit(1);
}
