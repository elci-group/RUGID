//! Recursive-descent parser for [`Scene`].

use super::lexer::{Token, TokenKind, lex};
use super::{Anchor, Element, Ignored, Kind, ParseError, Scene, Spatial, Vec3};
use crate::rdf::excerpt;

/// Deepest nesting accepted, counting the `@ontology` body. Goya's limit.
pub const MAX_DEPTH: usize = 256;

/// Parse a scene.
pub fn parse(source: &str) -> Result<Scene, ParseError> {
    let mut parser = Parser {
        tokens: lex(source)?,
        next: 0,
        depth: 0,
        ignored: Vec::new(),
        once: Vec::new(),
        wrapper_is_used: false,
    };
    parser.document()
}

struct Parser<'a> {
    tokens: Vec<Token<'a>>,
    next: usize,
    /// Bodies open around the current token
    depth: usize,
    ignored: Vec<Ignored>,
    /// Scene-level declarations seen that may appear only once
    once: Vec<&'a str>,
    /// Whether the `@ontology` body has a property that [`Element`] does not
    /// record, but that still makes it an element in its own right
    wrapper_is_used: bool,
}

type Result<T, E = ParseError> = std::result::Result<T, E>;

/// A key in a `key: value;` block and the words it accepts.
struct Choice {
    key: &'static str,
    values: &'static [&'static str],
    rule: Rule,
}

#[derive(PartialEq)]
enum Rule {
    Required,
    Optional,
    /// Optional, and the last one wins
    Repeatable,
}

const fn choice(key: &'static str, values: &'static [&'static str], rule: Rule) -> Choice {
    Choice { key, values, rule }
}

const SWITCH: &[&str] = &["enabled", "disabled"];
const DOMAINS: &[&str] = &["spherical", "hemispherical", "orbital", "navigation_graph"];
const STRATEGIES: &[&str] = &["anticipatory", "hybrid"];
const FALLBACKS: &[&str] = &["live", "none"];

const MODEL_OBSERVATION: &[Choice] = &[
    choice("domain", DOMAINS, Rule::Required),
    choice("interaction", &["orbit"], Rule::Optional),
    choice("zoom", SWITCH, Rule::Repeatable),
];
const MODEL_RENDERING: &[Choice] = &[
    choice("strategy", STRATEGIES, Rule::Required),
    choice("fidelity", &["high", "standard", "low"], Rule::Optional),
    choice("fallback", FALLBACKS, Rule::Repeatable),
];
const VIEWPORT_OBSERVATION: &[Choice] = &[
    choice("domain", DOMAINS, Rule::Required),
    choice("movement", &["constrained"], Rule::Optional),
    choice("zoom", SWITCH, Rule::Repeatable),
];
const VIEWPORT_RENDERING: &[Choice] = &[
    choice("strategy", STRATEGIES, Rule::Required),
    choice("anticipation", SWITCH, Rule::Repeatable),
    choice("fallback", FALLBACKS, Rule::Repeatable),
];
const VIEWPORT_LIFECYCLE: &[Choice] = &[
    choice("simulation", &["independent", "bound"], Rule::Required),
    choice(
        "rendering",
        &["visibility_bound", "continuous"],
        Rule::Required,
    ),
];

/// The parts of `@spatial.model`: strings, then blocks. All are required.
type SpatialParts = (
    &'static [&'static str],
    &'static [(&'static str, &'static [Choice])],
);
const MODEL: SpatialParts = (
    &["source"],
    &[
        ("observation", MODEL_OBSERVATION),
        ("rendering", MODEL_RENDERING),
    ],
);
const VIEWPORT: SpatialParts = (
    &["environment", "camera"],
    &[
        ("observation", VIEWPORT_OBSERVATION),
        ("rendering", VIEWPORT_RENDERING),
        ("lifecycle", VIEWPORT_LIFECYCLE),
    ],
);

impl<'a> Parser<'a> {
    fn document(&mut self) -> Result<Scene> {
        self.token(TokenKind::AtWord, "`@ontology`")
            .and_then(|word| match word {
                "ontology" => Ok(()),
                _ => Err(self.error("a scene starts with `@ontology`")),
            })?;
        let line = self.line();
        let name = self.name()?;
        let mut root = self.body()?;
        if self.next < self.tokens.len() {
            return Err(self.unexpected("the end of the file, after one `@ontology`"));
        }

        // The wrapper is syntax, not an element, if all it does is hold one.
        let mut children = std::mem::take(&mut root.children);
        let placeholder = root.placeholder.take(); // Goya does not count this one
        if children.len() == 1 && root == Element::default() && !self.wrapper_is_used {
            root = children.remove(0);
        } else {
            root = Element {
                name: name.to_string(),
                line,
                placeholder,
                children,
                ..root
            };
        }
        Ok(Scene {
            name: name.to_string(),
            root,
            ignored: std::mem::take(&mut self.ignored),
        })
    }

    /// `{ … }`, holding properties, declarations and child elements.
    fn body(&mut self) -> Result<Element> {
        self.symbol('{')?;
        if self.depth == MAX_DEPTH {
            return Err(self.error(format!("elements are nested more than {MAX_DEPTH} deep")));
        }
        self.depth += 1;

        let mut element = Element::default();
        let mut has_iden = false;
        while !self.skip_symbol('}') {
            match self.peek() {
                Some(token) if token.kind == TokenKind::AtWord => {
                    self.next += 1;
                    self.declaration(token, &mut element, &mut has_iden)?;
                }
                Some(token) if token.kind == TokenKind::Ident => {
                    self.next += 1;
                    self.property(token, &mut element)?;
                    self.skip_symbol(';');
                }
                _ => return Err(self.unexpected("a property, an element or `}`")),
            }
        }
        self.depth -= 1;
        Ok(element)
    }

    fn declaration(
        &mut self,
        word: Token<'a>,
        element: &mut Element,
        has_iden: &mut bool,
    ) -> Result<()> {
        let kind = match word.text {
            "cell" => Kind::Cell,
            "button" => Kind::Button,
            "input" => Kind::Input,

            "spatial" => {
                if element.spatial.is_some() {
                    return Err(self.error("an element can hold only one `@spatial`"));
                }
                element.spatial = Some(self.spatial()?);
                return Ok(());
            }

            // What a running application does, rather than what it looks like.
            "interaction" | "intent" | "template" => {
                let name = self.name()?;
                self.ignore(format!("@{} {name}", word.text), word.line);
                return self.skip_block();
            }
            "iden" => {
                if std::mem::replace(has_iden, true) {
                    return Err(self.error("an element can hold only one `@iden`"));
                }
                self.ignore("@iden", word.line);
                return self.skip_block();
            }
            "state" | "persistence" | "chromatics" | "apps" => {
                if self.depth != 1 {
                    return Err(self.error(format!(
                        "`@{}` belongs directly inside `@ontology`",
                        word.text
                    )));
                }
                if word.text != "apps" {
                    if self.once.contains(&word.text) {
                        return Err(
                            self.error(format!("a scene can hold only one `@{}`", word.text))
                        );
                    }
                    self.once.push(word.text);
                }
                let what = match word.text {
                    "chromatics" | "apps" => format!("@{} {}", word.text, self.name()?),
                    _ => format!("@{}", word.text),
                };
                self.ignore(what, word.line);
                return self.skip_block();
            }

            "desktop" | "draw" | "graphic" | "link" | "platform" => {
                return Err(self.error(format!("RUGID does not support `@{}`", word.text)));
            }
            _ => return Err(self.error(format!("there is no `@{}`", excerpt(word.text)))),
        };

        let name = self.name()?.to_string();
        let child = self.body()?;
        element.children.push(Element {
            name,
            kind,
            line: word.line,
            ..child
        });
        Ok(())
    }

    fn property(&mut self, key: Token<'a>, element: &mut Element) -> Result<()> {
        if key.text == "gestures" && self.at_symbol('{') {
            self.wrapper_is_used |= self.depth == 1;
            self.ignore(key.text, key.line);
            return self.skip_block();
        }
        self.symbol(':')?;

        // Goya spells these with either `-` or `_`; the rest only as listed.
        let name = match key.text {
            "position_p" | "extent_p" => key.text.to_string(),
            text => text.replace('_', "-"),
        };
        match name.as_str() {
            "id" => element.id = Some(self.string()?),
            "position" => element.position = Some(self.vec3()?),
            "extent" => element.extent = Some(self.vec3()?),
            "position_p" => element.position_p = Some(self.vec3()?),
            "extent_p" => element.extent_p = Some(self.vec3()?),
            "fill" => element.fill = Some(self.color()?),
            "stroke" => element.stroke = Some(self.color()?),
            "stroke-width" => element.stroke_width = Some(self.number()?),
            "stroke-width-p" => element.stroke_width_p = Some(self.number()?),
            "text" => element.text = Some(self.string()?),
            "text-size" => element.text_size = Some(self.number()?),
            "text-size-p" => element.text_size_p = Some(self.number()?),
            "placeholder" => element.placeholder = Some(self.string()?),
            "wrap" => {
                let columns = self.token(TokenKind::Number, "a number of columns")?;
                element.wrap = columns
                    .replace('_', "")
                    .parse()
                    .ok()
                    .filter(|columns| *columns > 0);
                if element.wrap.is_none() {
                    return Err(self.error("`wrap` is a whole number of columns, from 1"));
                }
            }
            "scroll" => {
                element.scroll = self.word(&["true", "false"])? == "true";
            }
            "text-anchor" => {
                element.anchor = Some(match self.word(&["start", "middle", "end"])? {
                    "start" => Anchor::Start,
                    "middle" => Anchor::Middle,
                    _ => Anchor::End,
                });
                self.ignore(key.text, key.line);
            }

            "present-when" | "fill-to" | "fill-period-s" | "appear-s" | "appear-from-p" => {
                return Err(self.error(format!("RUGID does not support `{}`", key.text)));
            }

            // Content and behaviour that a running application supplies.
            "text-from" | "image-from" => {
                self.wrapper_is_used |= self.depth == 1 && name == "text-from";
                self.state_reference()?;
                self.ignore(key.text, key.line);
            }
            "colour-group" => {
                self.token(TokenKind::Ident, "a colour group")?;
                if self.peek().is_some_and(|token| token.text == "when") {
                    self.next += 1;
                    self.state_reference()?;
                    self.word(&["is", "at-least", "at_least"])?;
                    self.scalar()?;
                }
                self.ignore(key.text, key.line);
            }
            _ => {
                self.wrapper_is_used |= self.depth == 1 && name == "drift-p";
                self.scalar()?;
                self.ignore(key.text, key.line);
            }
        }
        Ok(())
    }

    /// `.model { … }` or `.viewport { … }`, after `@spatial`.
    fn spatial(&mut self) -> Result<Spatial> {
        self.symbol('.')?;
        let is_model = self.word(&["model", "viewport"])? == "model";
        let (strings, blocks) = if is_model { MODEL } else { VIEWPORT };

        self.symbol('{')?;
        let mut found = vec![None; strings.len()];
        let mut opened = vec![false; blocks.len()];
        while !self.skip_symbol('}') {
            let key = self.token(TokenKind::Ident, "a spatial property or `}`")?;
            if let Some(i) = strings.iter().position(|name| *name == key) {
                self.symbol(':')?;
                found[i] = Some(self.string()?);
                self.skip_symbol(';');
            } else if let Some(i) = blocks.iter().position(|(name, _)| *name == key) {
                if std::mem::replace(&mut opened[i], true) {
                    return Err(self.error(format!("`{key}` is given twice")));
                }
                self.choices(blocks[i].1)?;
            } else {
                return Err(self.error(format!("there is no spatial property `{}`", excerpt(key))));
            }
        }

        let missing = std::iter::zip(strings, &found)
            .find(|(_, value)| value.is_none())
            .map(|(name, _)| *name)
            .or_else(|| {
                std::iter::zip(blocks, &opened)
                    .find(|(_, opened)| !**opened)
                    .map(|((name, _), _)| *name)
            });
        if let Some(name) = missing {
            return Err(self.error(format!("this `@spatial` needs `{name}`")));
        }
        Ok(match found.swap_remove(0) {
            Some(source) if is_model => Spatial::Model { source },
            _ => Spatial::Viewport,
        })
    }

    /// `{ key: word; … }`, checked against `choices`.
    fn choices(&mut self, choices: &[Choice]) -> Result<()> {
        self.symbol('{')?;
        let mut seen = vec![false; choices.len()];
        while !self.skip_symbol('}') {
            let key = self.token(TokenKind::Ident, "a spatial property or `}`")?;
            let Some(i) = choices.iter().position(|choice| choice.key == key) else {
                return Err(self.error(format!("there is no `{}` here", excerpt(key))));
            };
            self.symbol(':')?;
            self.word(choices[i].values)?;
            if std::mem::replace(&mut seen[i], true) && choices[i].rule != Rule::Repeatable {
                return Err(self.error(format!("`{key}` is given twice")));
            }
            self.skip_symbol(';');
        }
        for (choice, seen) in std::iter::zip(choices, seen) {
            if choice.rule == Rule::Required && !seen {
                return Err(self.error(format!("`{}` is missing", choice.key)));
            }
        }
        Ok(())
    }

    /// Skip `{ … }`, whatever is in it.
    fn skip_block(&mut self) -> Result<()> {
        while self
            .peek()
            .is_some_and(|token| token.kind == TokenKind::Ident)
        {
            self.next += 1;
        }
        self.symbol('{')?;
        let mut open = 1;
        while open > 0 {
            match self.peek().map(|token| token.kind) {
                Some(TokenKind::Symbol('{')) => open += 1,
                Some(TokenKind::Symbol('}')) => open -= 1,
                Some(_) => {}
                None => return Err(self.unexpected("`}`")),
            }
            self.next += 1;
        }
        Ok(())
    }

    /// Skip the value of a property that has no effect here.
    fn scalar(&mut self) -> Result<()> {
        match self.peek().map(|token| token.kind) {
            Some(TokenKind::Symbol('(')) => self.vec3().map(drop),
            Some(TokenKind::Symbol(_) | TokenKind::AtWord) | None => {
                Err(self.unexpected("a value"))
            }
            Some(_) => {
                self.next += 1;
                Ok(())
            }
        }
    }

    /// `state.key`
    fn state_reference(&mut self) -> Result<()> {
        self.word(&["state"])?;
        self.symbol('.')?;
        self.token(TokenKind::Ident, "the name of a state key")?;
        Ok(())
    }

    /// `(x, y)` or `(x, y, z)`
    fn vec3(&mut self) -> Result<Vec3> {
        self.symbol('(')?;
        let x = self.number()?;
        self.symbol(',')?;
        let y = self.number()?;
        let z = if self.skip_symbol(',') {
            self.number()?
        } else {
            0.0
        };
        self.symbol(')')?;
        Ok(Vec3 { x, y, z })
    }

    fn number(&mut self) -> Result<f64> {
        let text = self.token(TokenKind::Number, "a number")?;
        text.replace('_', "")
            .parse()
            .ok()
            .filter(|number: &f64| number.is_finite())
            .ok_or_else(|| self.error(format!("`{}` is not a usable number", excerpt(text))))
    }

    /// `#rgb`, `#rrggbb` or `#rrggbbaa`
    fn color(&mut self) -> Result<u32> {
        let text = self.token(TokenKind::Hex, "a colour such as `#1a2b3c`")?;
        let digits = &text[1..];
        let digits = match digits.len() {
            3 => digits.chars().flat_map(|digit| [digit, digit]).collect(),
            6 | 8 => digits[..6].to_string(),
            _ => return Err(self.error(format!("`{}` needs 3, 6 or 8 digits", excerpt(text)))),
        };
        u32::from_str_radix(&digits, 16).map_err(|e| self.error(e.to_string()))
    }

    fn string(&mut self) -> Result<String> {
        Ok(self
            .token(TokenKind::Str, "text in double quotes")?
            .to_string())
    }

    fn name(&mut self) -> Result<&'a str> {
        self.token(TokenKind::Ident, "a name")
    }

    /// One of the words in `allowed`.
    fn word(&mut self, allowed: &[&str]) -> Result<&'a str> {
        let what = format!("`{}`", allowed.join("`, `"));
        let word = self.token(TokenKind::Ident, &what)?;
        if allowed.contains(&word) {
            Ok(word)
        } else {
            Err(self.error(format!("expected {what}, not `{}`", excerpt(word))))
        }
    }

    fn symbol(&mut self, symbol: char) -> Result<()> {
        if self.skip_symbol(symbol) {
            Ok(())
        } else {
            Err(self.unexpected(&format!("`{symbol}`")))
        }
    }

    fn skip_symbol(&mut self, symbol: char) -> bool {
        let found = self.at_symbol(symbol);
        self.next += usize::from(found);
        found
    }

    fn at_symbol(&self, symbol: char) -> bool {
        self.peek()
            .is_some_and(|token| token.kind == TokenKind::Symbol(symbol))
    }

    /// Take the next token, which must be of `kind`.
    fn token(&mut self, kind: TokenKind, what: &str) -> Result<&'a str> {
        match self.peek() {
            Some(token) if token.kind == kind => {
                self.next += 1;
                Ok(token.text)
            }
            _ => Err(self.unexpected(what)),
        }
    }

    fn peek(&self) -> Option<Token<'a>> {
        self.tokens.get(self.next).copied()
    }

    fn ignore(&mut self, what: impl Into<String>, line: usize) {
        self.ignored.push(Ignored {
            what: what.into(),
            line,
        });
    }

    /// The line of the token last taken.
    fn line(&self) -> usize {
        self.tokens
            .get(self.next.saturating_sub(1))
            .map_or(1, |token| token.line)
    }

    /// An error about the token last taken.
    fn error(&self, message: impl Into<String>) -> ParseError {
        ParseError {
            message: message.into(),
            line: self.line(),
        }
    }

    /// An error about the next token.
    fn unexpected(&self, wanted: &str) -> ParseError {
        match self.peek() {
            Some(token) => ParseError {
                message: match token.kind {
                    TokenKind::AtWord => {
                        format!("expected {wanted}, not `@{}`", excerpt(token.text))
                    }
                    TokenKind::Str => format!("expected {wanted}, not text"),
                    _ => format!("expected {wanted}, not `{}`", excerpt(token.text)),
                },
                line: token.line,
            },
            None => self.error(format!("expected {wanted}, but the file ends")),
        }
    }
}
