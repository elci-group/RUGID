//! Behavioural contract of the RDF front end: it terminates on any input,
//! reports what it cannot understand, and honours the documented syntax.

use rugid::motion3d::OrbitAxis;
use rugid::ontology::{NodeContent, OntologicalNode, RelativeSize};
use rugid::rdf::{
    AnimationModifier, AttributeValue, Lexer, MAX_DEPTH, MAX_SOURCE_BYTES, RdfDocument, RdfError,
    parse_document, parse_file, parse_string,
};

fn parse(source: &str) -> RdfDocument {
    parse_document(source).unwrap_or_else(|e| panic!("{source:?} should parse: {e}"))
}

fn error(source: &str) -> RdfError {
    parse_string(source)
        .err()
        .unwrap_or_else(|| panic!("{source:?} should be rejected"))
}

/// Error line, for the variants that carry one.
fn error_line(source: &str) -> usize {
    match error(source) {
        RdfError::Lexer(_, line) | RdfError::Parser(_, line) | RdfError::Validation(_, line) => {
            line
        }
        other => panic!("{source:?} gave an error with no line: {other}"),
    }
}

fn first_child(source: &str) -> OntologicalNode {
    parse_string(source).unwrap().children.remove(0)
}

// ---------------------------------------------------------------- termination

#[test]
fn unclosed_bracket_is_an_error_not_an_endless_loop() {
    // These allocated without bound until the process was killed.
    assert_eq!(error_line("window:::title[a\n"), 1);
    assert_eq!(error_line("window:::title[a"), 1);
    assert_eq!(error_line("window:::title[a]\n\tpane:::id[\n"), 2);
}

#[test]
fn long_runs_of_junk_do_not_overflow_the_stack() {
    assert!(parse_string(&"!".repeat(500_000)).is_err());
    let orphans = format!(
        "window:::title[a]\n{}",
        "\t\t\tpane:::id[p]\n".repeat(100_000)
    );
    assert_eq!(error_line(&orphans), 2);
}

#[test]
fn nesting_is_bounded_and_the_bound_is_safe_to_reach() {
    let nested = |levels: usize| {
        let mut source = String::from("window:::title[a]\n");
        for level in 1..levels {
            source += &"\t".repeat(level);
            source += "pane:::id[p]\n";
        }
        source
    };
    assert!(parse_string(&nested(MAX_DEPTH)).is_ok());
    assert_eq!(error_line(&nested(MAX_DEPTH + 1)), MAX_DEPTH + 1);
}

#[test]
fn oversized_sources_are_refused() {
    let source = format!("#{}", "x".repeat(MAX_SOURCE_BYTES));
    assert!(matches!(error(&source), RdfError::Io(_)));

    let file = tempfile::NamedTempFile::new().unwrap();
    std::fs::write(file.path(), &source).unwrap();
    assert!(matches!(parse_file(file.path()), Err(RdfError::Io(_))));
}

/// Throw structured noise at the whole pipeline. Any panic, overflow or hang
/// fails the test. The generator is seeded, so a failure is reproducible.
#[test]
fn arbitrary_input_never_panics_or_hangs() {
    const FRAGMENTS: &[&str] = &[
        "window",
        "pane",
        "widget",
        "text",
        "shape3d",
        ":::",
        "::",
        ":",
        "[",
        "]",
        "{",
        "}",
        "~",
        "[~]",
        "{~}",
        "\n",
        "\n",
        "\t",
        "    ",
        " ",
        "\r\n",
        "#",
        "id",
        "extent",
        "origin",
        "move",
        "duration",
        "value",
        "0.5",
        "-1",
        "1e39",
        "nan",
        "flex",
        ",",
        "[0,0]",
        "[a]",
        "é",
        "🏠",
        "\u{feff}",
        "\0",
        "@",
        "window:::title[a]\n\t",
    ];
    let mut state = 0x9E37_79B9_7F4A_7C15_u64;
    let mut random = |bound: usize| {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        (state % bound as u64) as usize
    };

    for _ in 0..20_000 {
        let source: String = (0..random(40))
            .map(|_| FRAGMENTS[random(FRAGMENTS.len())])
            .collect();

        // Progress guarantee: at most one zero-width token per character.
        let limit = 2 * source.chars().count() + 2;
        let tokens = Lexer::new(&source).take(limit + 1).count();
        assert!(tokens <= limit, "lexer stalled on {source:?}");

        let _ = parse_string(&source);
    }
}

// ------------------------------------------------------------ honest errors

#[test]
fn lines_that_are_not_understood_are_reported() {
    assert_eq!(error_line("@ontology x {\n}\n"), 1);
    assert_eq!(error_line("window:::title[a]\nhello\n"), 2);
    assert_eq!(error_line("window:::title[a]\n\tpane::id[p]\n"), 2);
    assert_eq!(error_line("window:::title[a] trailing\n"), 1);
    assert_eq!(error_line("window:::title[a]::\n"), 1);
    assert_eq!(error_line("blob:::id[a]\n"), 1);
    assert_eq!(error_line("::duration[60]\n"), 1);
}

#[test]
fn misaligned_indentation_is_reported_instead_of_dropping_nodes() {
    assert_eq!(error_line("window:::title[a]\n   pane:::id[p]\n"), 2);
    assert_eq!(error_line("window:::title[a]\n\t\tpane:::id[p]\n"), 2);
}

#[test]
fn wrongly_typed_attributes_are_reported_instead_of_defaulted() {
    for attribute in [
        "extent[lots]",
        "extent[0.5]",
        "extent[1,nan]",
        "extent_s[wide]",
        "origin[left,top]",
        "opacity[half]",
        "radius[big]",
        "shape[blob]",
    ] {
        let source = format!("window:::title[a]\n\tpane:::id[p]\n\t\twidget:::{attribute}\n");
        assert!(
            matches!(error(&source), RdfError::Validation(_, 3)),
            "{attribute}"
        );
    }
    assert_eq!(error_line("window:::\n\tshape3d:::type[banana]\n"), 2);
}

#[test]
fn error_messages_do_not_echo_huge_values() {
    let source = format!("window:::\n\tpane:::extent[{}]\n", "x".repeat(1_000_000));
    assert!(error(&source).to_string().len() < 400);
}

// -------------------------------------------------------- documented syntax

#[test]
fn blank_and_comment_lines_do_not_affect_structure() {
    for filler in [
        "",
        "\t",
        "\t\t",
        "  ",
        "# note",
        "\t\t\t\t# note",
        " \t# note",
    ] {
        let source = format!(
            "window:::title[a]\n\tpane:::id[p]\n\t\twidget:::id[one]\n{filler}\n\t\twidget:::id[two]\n"
        );
        let pane = &parse(&source).roots[0].children[0];
        assert_eq!(pane.children.len(), 2, "filler {filler:?}");
    }
}

#[test]
fn tabs_spaces_crlf_and_bom_are_equivalent() {
    let tabs = "window:::title[a]\n\tpane:::id[p]\n\t\twidget:::id[w]\n";
    for source in [
        tabs.replace('\t', "    "),
        tabs.replace('\n', "\r\n"),
        format!("\u{feff}{tabs}"),
    ] {
        let doc = parse(&source);
        assert_eq!(doc.roots[0].children[0].children.len(), 1, "{source:?}");
    }
}

#[test]
fn text_that_looks_numeric_is_still_text() {
    for label in [
        "42", "1,2", "12:30", "flex", "nan", "Infinity", "007", "1.50", "~", "a[0]",
    ] {
        let source = format!(
            "window:::title[{label}]\n\tpane:::id[p]\n\t\twidget:::id[w]\n\t\t\ttext:::value[{label}]\n"
        );
        let doc = parse(&source);
        assert_eq!(doc.roots[0].get_str("title"), Some(label));
        let widget = &parse_string(&source).unwrap().children[0].children[0];
        let NodeContent::TextCell { text, .. } = &widget.children[0].content else {
            panic!("expected a text cell");
        };
        assert_eq!(text.content, label);
    }
}

#[test]
fn text_accepts_the_content_alias_from_the_book() {
    let node = first_child("window:::\n\ttext:::content[Hello World]\n");
    let NodeContent::TextCell { text, .. } = node.content else {
        panic!("expected a text cell");
    };
    assert_eq!(text.content, "Hello World");
}

#[test]
fn flex_works_on_either_axis_of_an_extent() {
    let size = |extent: &str| {
        let space = first_child(&format!("window:::\n\tpane:::extent[{extent}]\n")).local_space;
        (space.extent_s, space.extent_p)
    };
    assert_eq!(
        size("flex,0.5"),
        (RelativeSize::Flex(1.0), RelativeSize::Percent(0.5))
    );
    assert_eq!(
        size("0.5, flex"),
        (RelativeSize::Percent(0.5), RelativeSize::Flex(1.0))
    );
    assert_eq!(
        size("flex"),
        (RelativeSize::Flex(1.0), RelativeSize::Flex(1.0))
    );
    assert_eq!(
        size("0.2,0.4"),
        (RelativeSize::Percent(0.2), RelativeSize::Percent(0.4))
    );
}

#[test]
fn continuation_lines_extend_the_element_above() {
    let doc = parse(
        "window:::title[a]\n\
         \tpane:::id[p]\n\
         \t\twidget:::id[one]\n\
         \t\t\t::move[0,0]~[0.7,0]::duration[90]\n\
         \t\t\t# a comment between continuations\n\
         \t\t\t::opacity[0.5]\n\
         \t\twidget:::id[two]\n",
    );
    let widgets = &doc.roots[0].children[0].children;
    assert_eq!(widgets.len(), 2, "lines after a continuation must survive");
    assert_eq!(widgets[0].get_float("opacity"), Some(0.5));

    let Some(AttributeValue::Animation(anim)) = widgets[0].attributes.get("move") else {
        panic!("expected an animation");
    };
    assert_eq!(anim.duration, Some(90));
}

#[test]
fn every_animation_modifier_is_recognised() {
    use AnimationModifier::{Rebound, Sawtooth, Singular};
    for (attribute, kind, from, to) in [
        (
            "move[0,0]~[1,0.5]",
            Singular,
            vec![0.0, 0.0],
            vec![1.0, 0.5],
        ),
        (
            "move[0,0]{~}[1,0.5]",
            Rebound,
            vec![0.0, 0.0],
            vec![1.0, 0.5],
        ),
        (
            "move[0,0][~][1,0.5]",
            Sawtooth,
            vec![0.0, 0.0],
            vec![1.0, 0.5],
        ),
        ("move~[90]", Singular, vec![0.0], vec![90.0]),
        ("move{~}[15]", Rebound, vec![0.0], vec![15.0]),
        ("move[~][360]", Sawtooth, vec![0.0], vec![360.0]),
        ("move~90", Singular, vec![0.0], vec![90.0]),
        ("move~-4.5", Singular, vec![0.0], vec![-4.5]),
    ] {
        // `after` proves the rest of the line is still read.
        let doc = parse(&format!("widget:::{attribute}::after[yes]"));
        let node = &doc.roots[0];
        assert_eq!(node.get_str("after"), Some("yes"), "{attribute}");
        let Some(AttributeValue::Animation(anim)) = node.attributes.get("move") else {
            panic!("{attribute} is not an animation");
        };
        assert_eq!((anim.anim_type, &anim.from, &anim.to), (kind, &from, &to));
    }
}

#[test]
fn hyphenated_attributes_and_flags_do_not_end_the_line() {
    let doc = parse("widget:::stroke-width[2]::clip::fill[#fff]");
    let node = &doc.roots[0];
    assert_eq!(node.get_float("stroke-width"), Some(2.0));
    assert!(node.attributes.contains_key("clip"));
    assert_eq!(node.get_str("fill"), Some("#fff"));
}

#[test]
fn orbit_reads_an_inline_axis_and_radians_per_frame() {
    let orbit = |attributes: &str| {
        first_child(&format!("window:::\n\tshape3d:::{attributes}\n"))
            .local_space
            .orbit_3d
            .unwrap()
    };
    let full = orbit("orbit[radius:0.2,speed:0.02,axis:x]");
    assert_eq!(full.axis, OrbitAxis::X);
    assert!((full.speed - 0.02_f32.to_degrees()).abs() < 1e-5);
    assert_eq!(orbit("orbit[radius:0.2]").axis, OrbitAxis::Y);
}
