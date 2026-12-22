//! RDF Parser - Builds AST from token stream
//!
//! Parses the hierarchical structure based on indentation and
//! attribute syntax.
//!
//! The parser is iterative and bounded: nesting is capped at [`MAX_DEPTH`],
//! which also bounds the recursive passes that later walk the tree. Anything
//! it does not understand is an error with a line number, never a skipped line.

use super::RdfError;
use super::ast::{
    AnimationModifier, AnimationValue, AttributeValue, ElementClass, RdfDocument, RdfNode,
};
use super::lexer::{Token, TokenType};
use std::collections::HashMap;
use std::str::FromStr;

/// Deepest element nesting the parser accepts.
pub const MAX_DEPTH: usize = 128;

pub struct Parser {
    tokens: Vec<Token>,
    position: usize,
    current_line: usize,
}

impl Parser {
    pub fn new(tokens: Vec<Token>) -> Self {
        Self {
            tokens,
            position: 0,
            current_line: 1,
        }
    }

    fn peek_type(&self) -> Option<TokenType> {
        self.tokens
            .get(self.position)
            .map(|token| token.token_type.clone())
    }

    /// Consume the next token if it has the given type.
    fn accept(&mut self, wanted: TokenType) -> Option<Token> {
        let token = self.tokens.get(self.position)?;
        if token.token_type != wanted {
            return None;
        }
        self.current_line = token.line;
        self.position += 1;
        Some(token.clone())
    }

    fn expect(&mut self, wanted: TokenType, description: &str) -> Result<Token, RdfError> {
        self.accept(wanted)
            .ok_or_else(|| self.unexpected(description))
    }

    /// Error for the token at the current position.
    fn unexpected(&self, expected: &str) -> RdfError {
        match self.tokens.get(self.position) {
            Some(token) if token.token_type == TokenType::Invalid => {
                RdfError::Lexer(token.value.clone(), token.line)
            }
            Some(token) if token.token_type == TokenType::Newline => RdfError::Parser(
                format!("expected {expected}, found end of line"),
                token.line,
            ),
            Some(token) => RdfError::Parser(
                format!("expected {expected}, found `{}`", excerpt(&token.value)),
                token.line,
            ),
            None => RdfError::Parser(
                format!("expected {expected}, found end of input"),
                self.current_line,
            ),
        }
    }

    pub fn parse(&mut self) -> Result<RdfDocument, RdfError> {
        let mut roots = Vec::new();
        // The path from a root to the most recent node: `open[n]` is at level n.
        let mut open: Vec<RdfNode> = Vec::new();

        loop {
            while self.accept(TokenType::Newline).is_some()
                || self.accept(TokenType::Comment).is_some()
            {}
            if self.peek_type().is_none() {
                break;
            }

            let indent = match self.accept(TokenType::Indent) {
                Some(token) => token.value.parse().unwrap_or(0),
                None => 0,
            };

            if self.accept(TokenType::AttributeSeparator).is_some() {
                // `::attr[…]` on its own line continues the element above it.
                let Some(node) = open.last_mut() else {
                    return Err(RdfError::Parser(
                        "`::` continues an element, but there is none above it".to_string(),
                        self.current_line,
                    ));
                };
                self.parse_attributes(node)?;
            } else {
                let node = self.parse_element(indent)?;
                if indent > open.len() {
                    return Err(RdfError::Parser(
                        format!(
                            "indented {indent} levels, but the line above allows at most {}",
                            open.len()
                        ),
                        node.line,
                    ));
                }
                if indent >= MAX_DEPTH {
                    return Err(RdfError::Parser(
                        format!("nested deeper than {MAX_DEPTH} levels"),
                        node.line,
                    ));
                }
                close_to_level(indent, &mut open, &mut roots);
                open.push(node);
            }

            if !matches!(
                self.peek_type(),
                None | Some(TokenType::Newline | TokenType::Comment)
            ) {
                return Err(self.unexpected("`::` or end of line"));
            }
        }

        close_to_level(0, &mut open, &mut roots);
        Ok(RdfDocument { roots })
    }

    fn parse_element(&mut self, indent: usize) -> Result<RdfNode, RdfError> {
        let name = self.expect(TokenType::Element, "an element such as `widget:::`")?;
        let element = ElementClass::from_str(&name.value).map_err(|_| {
            RdfError::Parser(
                format!("Unknown element type: {}", excerpt(&name.value)),
                name.line,
            )
        })?;

        let mut node = RdfNode::new(element, name.line, indent);
        self.expect(TokenType::ElementSeparator, "`:::`")?;
        // `window:::` with no attributes is allowed.
        if self.peek_type() == Some(TokenType::AttributeName) {
            self.parse_attributes(&mut node)?;
        }
        Ok(node)
    }

    /// attributes := attribute ( `::` attribute )*
    fn parse_attributes(&mut self, node: &mut RdfNode) -> Result<(), RdfError> {
        loop {
            self.parse_attribute(node)?;
            if self.accept(TokenType::AttributeSeparator).is_none() {
                return Ok(());
            }
        }
    }

    /// attribute := name | name value | name [ value ] modifier value
    fn parse_attribute(&mut self, node: &mut RdfNode) -> Result<(), RdfError> {
        let name = self
            .expect(TokenType::AttributeName, "an attribute name")?
            .value;

        // `rotatex~[90]` has no starting value; it animates from zero.
        let raw_from = match self.parse_modifier()? {
            Some(anim_type) => {
                let to = parse_floats(&self.parse_target()?);
                let from = vec![0.0; to.len().max(1)];
                node.source.remove(&name);
                node.attributes.insert(name, animation(anim_type, from, to));
                return Ok(());
            }
            None if self.peek_type() == Some(TokenType::OpenBracket) => self.parse_bracketed()?,
            None => String::new(), // A flag, such as `clip`.
        };

        let value = parse_value(&raw_from);
        if let Some(anim_type) = self.parse_modifier()? {
            let from = value.floats();
            let to = parse_floats(&self.parse_target()?);
            node.source.remove(&name);
            node.attributes.insert(name, animation(anim_type, from, to));
        } else {
            node.source.insert(name.clone(), raw_from);
            node.attributes.insert(name, value);
        }
        Ok(())
    }

    /// value := `[` text? `]`
    fn parse_bracketed(&mut self) -> Result<String, RdfError> {
        self.expect(TokenType::OpenBracket, "`[`")?;
        let raw = match self.peek_type() {
            // `value[~]` with nothing after it is just the text "~".
            Some(TokenType::Tilde) => self.accept(TokenType::Tilde),
            _ => self.accept(TokenType::Value),
        }
        .map(|token| token.value.trim().to_string())
        .unwrap_or_default();
        self.expect(TokenType::CloseBracket, "`]`")?;
        Ok(raw)
    }

    /// An animation's destination: `[90]`, or the bare number in `rotatey~90`.
    fn parse_target(&mut self) -> Result<String, RdfError> {
        match self.accept(TokenType::Value) {
            Some(number) => Ok(number.value),
            None => self.parse_bracketed(),
        }
    }

    /// modifier := `~` | `{~}` | `[~]` (the last only when a value follows)
    fn parse_modifier(&mut self) -> Result<Option<AnimationModifier>, RdfError> {
        use TokenType::{CloseBrace, CloseBracket, OpenBrace, OpenBracket, Tilde};

        if self.accept(Tilde).is_some() {
            return Ok(Some(AnimationModifier::Singular));
        }
        if self.accept(OpenBrace).is_some() {
            self.expect(Tilde, "`~` in `{~}`")?;
            self.expect(CloseBrace, "`}` in `{~}`")?;
            return Ok(Some(AnimationModifier::Rebound));
        }

        let sawtooth = [OpenBracket, Tilde, CloseBracket, OpenBracket];
        let upcoming = self.tokens[self.position..].iter().map(|t| &t.token_type);
        if upcoming.take(sawtooth.len()).eq(sawtooth.iter()) {
            self.position += 3;
            return Ok(Some(AnimationModifier::Sawtooth));
        }
        Ok(None)
    }
}

/// Shorten source text for an error message; a value can be megabytes long.
pub(super) fn excerpt(text: &str) -> String {
    const LIMIT: usize = 60;
    match text.char_indices().nth(LIMIT) {
        Some((end, _)) => format!("{}…", &text[..end]),
        None => text.to_string(),
    }
}

/// Finish every open node at `level` or deeper, attaching it to its parent.
fn close_to_level(level: usize, open: &mut Vec<RdfNode>, roots: &mut Vec<RdfNode>) {
    while open.len() > level {
        let Some(mut node) = open.pop() else { return };

        // `duration` is written as a sibling of the animation it times, and may
        // arrive on a continuation line, so it can only be applied at the end.
        if let Some(frames) = node.get_float("duration").filter(|f| *f >= 1.0) {
            for value in node.attributes.values_mut() {
                if let AttributeValue::Animation(anim) = value {
                    anim.duration = Some(frames as u64);
                }
            }
        }

        match open.last_mut() {
            Some(parent) => parent.children.push(node),
            None => roots.push(node),
        }
    }
}

fn animation(anim_type: AnimationModifier, from: Vec<f32>, to: Vec<f32>) -> AttributeValue {
    AttributeValue::Animation(AnimationValue {
        anim_type,
        from,
        to,
        duration: None,
    })
}

/// Parse a number, rejecting `nan`, `inf` and overflow: none of them is a
/// meaningful coordinate, and all of them are plausible text.
pub(super) fn parse_finite(raw: &str) -> Option<f32> {
    raw.trim().parse::<f32>().ok().filter(|f| f.is_finite())
}

fn parse_floats(raw: &str) -> Vec<f32> {
    raw.split(',').filter_map(parse_finite).collect()
}

/// Interpret an attribute's text. The original text stays available through
/// [`RdfNode::get_str`], so guessing "number" here never loses a label.
fn parse_value(raw: &str) -> AttributeValue {
    if raw.eq_ignore_ascii_case("flex") {
        return AttributeValue::Flex;
    }

    // key:value,key:value
    if raw.contains(':') && !raw.starts_with('#') && !raw.starts_with('@') {
        let map: HashMap<String, f32> = raw
            .split(',')
            .filter_map(|pair| pair.split_once(':'))
            .filter_map(|(k, v)| Some((k.trim().to_string(), parse_finite(v)?)))
            .collect();
        if !map.is_empty() {
            return AttributeValue::Object(map);
        }
    }

    let numbers: Option<Vec<f32>> = raw.split(',').map(parse_finite).collect();
    match numbers.as_deref() {
        Some([x]) => AttributeValue::Float(*x),
        Some([x, y]) => AttributeValue::Point2D(*x, *y),
        Some([x, y, z]) => AttributeValue::Point3D(*x, *y, *z),
        _ => AttributeValue::String(raw.to_string()),
    }
}

#[cfg(test)]
mod tests {
    use super::super::lexer::Lexer;
    use super::*;

    fn parse(input: &str) -> Result<RdfDocument, RdfError> {
        let lexer = Lexer::new(input);
        let tokens: Vec<Token> = lexer.collect();
        let mut parser = Parser::new(tokens);
        parser.parse()
    }

    #[test]
    fn test_simple_window() {
        let doc = parse("window:::title[Test]::sdims[100,100]").unwrap();
        assert_eq!(doc.roots.len(), 1);
        assert_eq!(doc.roots[0].element, ElementClass::Window);
        assert!(doc.roots[0].get_str("title").is_some());
    }

    #[test]
    fn test_nested_hierarchy() {
        let input = r#"
window:::title[App]::sdims[100,100]
	pane:::id[main]::parent[App]::origin[0,0]::extent[1.0,1.0]
		widget:::id[btn]::parent[main]::extent[0.1,0.1]
"#;
        let doc = parse(input).unwrap();
        assert_eq!(doc.roots.len(), 1);
        assert_eq!(doc.roots[0].children.len(), 1);
        assert_eq!(doc.roots[0].children[0].children.len(), 1);
    }

    #[test]
    fn test_point_parsing() {
        let doc = parse("widget:::origin[0.5,0.3]").unwrap();
        let point = doc.roots[0].get_point("origin");
        assert!(point.is_some());
        let (x, y) = point.unwrap();
        assert!((x - 0.5).abs() < 0.01);
        assert!((y - 0.3).abs() < 0.01);
    }
}
