//! Checks `rugid::gscene` against `goya-lang`, the definition of `@ontology`.
//!
//! ```text
//! tools/goya-parity/run.sh [SCENE…]
//! ```
//!
//! Without arguments it compares every `.gscene` file in the pinned Goya
//! revision, variants of each with a few tokens changed, and random scenes. A
//! scene that Goya accepts must load in RUGID, with the same elements in the
//! same places. One that Goya refuses must not, unless RUGID says that it left
//! part unchecked. Scenes given as arguments must also be valid.

use rugid::gscene;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

/// Variants tried of each scene.
const VARIANTS: usize = 300;
const RANDOM_SCENES: usize = 50_000;
const VIEWPORTS: [(f64, f64); 3] = [(800.0, 600.0), (390.0, 844.0), (33.3, 0.7)];

fn main() -> ExitCode {
    let mut tally = Tally::default();
    let arguments: Vec<PathBuf> = std::env::args_os().skip(1).map(PathBuf::from).collect();
    for path in &arguments {
        tally.compare(&path.display().to_string(), &read(path));
    }
    let all_valid = arguments.is_empty() || tally.valid == arguments.len();

    if arguments.is_empty() {
        let mut scenes = Vec::new();
        find_scenes(
            Path::new(concat!(env!("CARGO_MANIFEST_DIR"), "/goya")),
            &mut scenes,
        );
        assert!(scenes.len() > 50, "found only {} scenes", scenes.len());
        scenes.sort();

        let mut random = Random(0x9e37_79b9_7f4a_7c15);
        for path in scenes {
            let (name, scene) = (path.display().to_string(), read(&path));
            tally.compare(&name, &scene);
            for _ in 0..VARIANTS {
                tally.compare(&format!("variant of {name}"), &mutate(&scene, &mut random));
            }
        }
        for _ in 0..RANDOM_SCENES {
            let mut scene = format!("@ontology s {{ {} ", properties(&mut random, 8));
            elements(&mut random, 1, &mut scene);
            scene.push('}');
            tally.compare("random scene", &scene);
        }
    }

    println!(
        "{} scenes compared: {} valid, {} left unchecked, {} read differently",
        tally.compared, tally.valid, tally.unchecked, tally.different
    );
    if tally.different == 0 && all_valid {
        ExitCode::SUCCESS
    } else {
        ExitCode::FAILURE
    }
}

fn read(path: &Path) -> String {
    std::fs::read_to_string(path).unwrap_or_else(|e| panic!("cannot read {}: {e}", path.display()))
}

#[derive(Default)]
struct Tally {
    compared: usize,
    valid: usize,
    unchecked: usize,
    different: usize,
}

impl Tally {
    fn compare(&mut self, name: &str, scene: &str) {
        self.compared += 1;
        match compare(scene) {
            Ok(Outcome::Valid) => self.valid += 1,
            Ok(Outcome::Invalid) => {}
            Ok(Outcome::Unchecked) => self.unchecked += 1,
            Err(difference) => {
                self.different += 1;
                if self.different <= 5 {
                    println!("{name}: {difference}\n{scene}\n");
                }
            }
        }
    }
}

enum Outcome {
    Valid,
    Invalid,
    /// Goya refuses something that RUGID reports as ignored
    Unchecked,
}

/// What both make of `source`, or how they differ.
fn compare(source: &str) -> Result<Outcome, String> {
    let (goya, rugid) = match (goya_lang::parse(source), gscene::parse(source)) {
        (Ok(goya), Ok(rugid)) => (goya, rugid),
        (Err(_), Err(_)) => return Ok(Outcome::Invalid),
        (Ok(_), Err(e)) => return Err(format!("only Goya accepts it: {e}")),
        (Err(_), Ok(rugid)) if !rugid.ignored.is_empty() => return Ok(Outcome::Unchecked),
        (Err(e), Ok(_)) => return Err(format!("only RUGID accepts it: {e:?}")),
    };

    for (width, height) in VIEWPORTS {
        let expected = goya_lang::layout(&goya, width, height);
        let scrolled = expected.scrolled_nodes(&Default::default());
        let actual = gscene::layout(&rugid, width, height);
        if scrolled.len() != actual.nodes.len() {
            return Err(format!(
                "{} elements in Goya, {} in RUGID",
                scrolled.len(),
                actual.nodes.len()
            ));
        }
        for (goya, rugid) in scrolled.iter().zip(&actual.nodes) {
            let parent = rugid.parent.map(|parent| &actual.nodes[parent]);
            let (goya, rugid) = (
                Summary {
                    name: &goya.name,
                    parent: goya.parent.as_deref(),
                    kind: (goya.is_button, goya.is_input),
                    rect: (goya.rect.x, goya.rect.y, goya.rect.width, goya.rect.height),
                    clip: goya.clip.map(|c| (c.x, c.y, c.width, c.height)),
                    colors: (goya.fill, goya.stroke),
                    text: (goya.text.as_deref(), goya.placeholder.as_deref()),
                    sizes: (goya.text_size_mp, goya.stroke_width_mp),
                    anchor: format!("{:?}", goya.anchor),
                    scroll: goya.scroll,
                },
                Summary {
                    name: &rugid.element.name,
                    parent: parent.map(|parent| parent.element.name.as_str()),
                    kind: (
                        rugid.element.kind == gscene::Kind::Button,
                        rugid.element.kind == gscene::Kind::Input,
                    ),
                    rect: (
                        rugid.rect.x,
                        rugid.rect.y,
                        rugid.rect.width,
                        rugid.rect.height,
                    ),
                    clip: rugid.clip.map(|c| (c.x, c.y, c.width, c.height)),
                    colors: (rugid.element.fill, rugid.element.stroke),
                    text: (rugid.text.as_deref(), rugid.element.placeholder.as_deref()),
                    sizes: (rugid.text_size, rugid.stroke_width),
                    anchor: format!("{:?}", rugid.element.anchor.unwrap_or_default()),
                    scroll: rugid.element.scroll,
                },
            );
            if goya != rugid {
                return Err(format!(
                    "at {width}x{height}\n  Goya:  {goya:?}\n  RUGID: {rugid:?}"
                ));
            }
        }
    }
    Ok(Outcome::Valid)
}

/// Everything about an element that both sides must agree on.
#[derive(Debug, PartialEq)]
struct Summary<'a> {
    name: &'a str,
    parent: Option<&'a str>,
    kind: (bool, bool),
    rect: (i64, i64, i64, i64),
    clip: Option<(i64, i64, i64, i64)>,
    colors: (Option<u32>, Option<u32>),
    text: (Option<&'a str>, Option<&'a str>),
    sizes: (Option<i64>, Option<i64>),
    anchor: String,
    scroll: bool,
}

/// `source` with up to four tokens removed, repeated, swapped or replaced.
fn mutate(source: &str, random: &mut Random) -> String {
    let Ok(tokens) = goya_lang::lex(source) else {
        // Not even tokens: change a character instead.
        let mut chars: Vec<char> = source.chars().collect();
        if !chars.is_empty() {
            let at = random.below(chars.len());
            chars[at] = *random.pick(&['"', '{', '}', '@', '#', ' ', '\n', '%']);
        }
        return chars.into_iter().collect();
    };
    let mut parts: Vec<String> = tokens
        .iter()
        .map(|token| source[token.byte_start..token.byte_end].to_string())
        .collect();
    for _ in 0..=random.below(4) {
        if parts.is_empty() {
            break;
        }
        let at = random.below(parts.len());
        let other = random.below(parts.len());
        match random.below(6) {
            0 => drop(parts.remove(at)),
            1 => parts.insert(at, parts[other].clone()),
            2 => parts.swap(at, other),
            _ => {
                let kind = parts[at].chars().next().unwrap_or(' ');
                parts[at] = random.pick(similar(kind)).to_string();
            }
        }
    }
    parts.join(" ")
}

/// Things to write in place of a token that starts with `first`.
fn similar(first: char) -> &'static [&'static str] {
    match first {
        '0'..='9' | '-' | '+' | '.' => &[
            "0",
            "-1",
            "0.5",
            "1",
            "2.5",
            "1_0",
            "-0",
            "+3",
            ".5",
            "7.",
            "99999",
            "0.333",
            "1.2.3",
            "9999999999999999999999",
            "_",
            "-",
        ],
        '#' => &["#fff", "#12345678", "#1234", "#", "#0000ff"],
        '"' => &[
            "\"\"",
            "\"one two  three\nfour\"",
            "\"🏳️‍🌈é日本 supercalifragilistic\"",
            "\" a\"",
        ],
        '@' => &[
            "@cell",
            "@button",
            "@input",
            "@iden",
            "@state",
            "@template",
            "@draw",
            "@shape",
            "@universal",
            "@spatial",
            "@ontology",
        ],
        '{' | '}' | '(' | ')' | ':' | ';' | ',' | '=' => {
            &["{", "}", "(", ")", ":", ";", ",", ".", "+", "="]
        }
        _ => &[
            "id",
            "position",
            "extent",
            "position_p",
            "extent_p",
            "position-p",
            "fill",
            "stroke",
            "stroke-width",
            "stroke_width_p",
            "text",
            "text-size",
            "text_size_p",
            "text-anchor",
            "text_from",
            "wrap",
            "scroll",
            "placeholder",
            "max-length",
            "drift-p",
            "present-when",
            "gestures",
            "glow",
            "true",
            "false",
            "middle",
            "x",
        ],
    }
}

/// Up to three elements, and what is in them.
fn elements(random: &mut Random, depth: usize, scene: &mut String) {
    if depth > 5 {
        return;
    }
    for i in 0..random.below(4) {
        let kind = random.pick(&["cell", "cell", "button", "input"]);
        let properties = properties(random, 3);
        scene.push_str(&format!("@{kind} e{depth}{i} {{ {properties}"));
        elements(random, depth + 1, scene);
        scene.push_str("} ");
    }
}

/// Properties, each present one time in `rarity`.
fn properties(random: &mut Random, rarity: usize) -> String {
    let mut out = String::new();
    for name in [
        "id",
        "position",
        "extent",
        "position_p",
        "extent_p",
        "fill",
        "stroke",
        "stroke-width",
        "stroke_width_p",
        "text",
        "text_size",
        "text-size-p",
        "wrap",
        "scroll",
        "text-anchor",
        "placeholder",
        "text-from",
        "gestures",
        "drift-p",
        "max-length",
        "unknown",
    ] {
        if random.below(rarity) > 0 {
            continue;
        }
        let points = [
            "0",
            "-7",
            "12.5",
            "40",
            "300",
            "2_000",
            "0.0004",
            "99999999999999999999",
        ];
        let fractions = ["0", "-0.5", "0.1", "0.333", "0.5", "1", "1.5", "40"];
        let number = |random: &mut Random| {
            let from: &[&str] = if name.ends_with('p') {
                &fractions
            } else {
                &points
            };
            random.pick(from).to_string()
        };
        let value = match name {
            "position" | "extent" | "position_p" | "extent_p" | "drift-p" => {
                format!("({}, {})", number(random), number(random))
            }
            "stroke-width" | "stroke_width_p" | "text_size" | "text-size-p" => number(random),
            "fill" | "stroke" => random.pick(&["#abc", "#0f1e2d", "#0f1e2d80"]).to_string(),
            "wrap" => random.pick(&["1", "2", "5", "9", "40"]).to_string(),
            "scroll" => random.pick(&["true", "true", "false"]).to_string(),
            "text-anchor" => random.pick(&["start", "middle", "end"]).to_string(),
            "text-from" => "state.key".to_string(),
            "max-length" => "8".to_string(),
            "gestures" => {
                out.push_str("gestures { copy: deny } ");
                continue;
            }
            _ => {
                let mut text = String::from("\"");
                for _ in 0..random.below(12) {
                    text.push_str(random.pick(&[
                        "a",
                        "bc",
                        "word",
                        " ",
                        " ",
                        "  ",
                        "\n",
                        "é",
                        "e\u{301}",
                        "👩‍👩‍👧",
                        "🇫🇷",
                        "日",
                    ]));
                }
                text + "\""
            }
        };
        out.push_str(&format!("{name}: {value} "));
    }
    out
}

/// A small generator, so that every run tries the same variants.
struct Random(u64);

impl Random {
    fn below(&mut self, limit: usize) -> usize {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 16) as usize % limit
    }

    fn pick<'a, T>(&mut self, from: &'a [T]) -> &'a T {
        &from[self.below(from.len())]
    }
}

fn find_scenes(directory: &Path, scenes: &mut Vec<PathBuf>) {
    for entry in std::fs::read_dir(directory).expect("cannot list a directory") {
        let path = entry.expect("cannot list a directory").path();
        if path.is_dir() {
            find_scenes(&path, scenes);
        } else if path
            .extension()
            .is_some_and(|extension| extension == "gscene")
        {
            scenes.push(path);
        }
    }
}
