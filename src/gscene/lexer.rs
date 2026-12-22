//! Tokeniser, matching `goya_lang::lex` token for token.

use super::ParseError;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(super) enum TokenKind {
    /// `@cell`, without the `@`
    AtWord,
    Ident,
    Number,
    /// Without its quotes. There are no escapes, and it may span lines.
    Str,
    /// `#` and any number of hex digits
    Hex,
    /// One of `{}():;,+.=`
    Symbol(char),
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(super) struct Token<'a> {
    pub kind: TokenKind,
    pub text: &'a str,
    pub line: usize,
}

pub(super) fn lex(source: &str) -> Result<Vec<Token<'_>>, ParseError> {
    let mut tokens = Vec::new();
    let mut rest = source;
    let mut line = 1;

    while let Some(c) = rest.chars().next() {
        let next = rest[c.len_utf8()..].chars().next();
        let (kind, len) = match c {
            '\n' | ' ' | '\t' | '\r' => {
                line += usize::from(c == '\n');
                rest = &rest[1..];
                continue;
            }
            '/' if next == Some('/') => {
                rest = &rest[rest.find('\n').unwrap_or(rest.len())..];
                continue;
            }
            '{' | '}' | '(' | ')' | ':' | ';' | ',' | '=' => (TokenKind::Symbol(c), 1),
            // `+` and `.` start a number only when one follows directly.
            '+' if !next.is_some_and(|n| n.is_ascii_digit() || n == '.') => {
                (TokenKind::Symbol(c), 1)
            }
            '.' if !next.is_some_and(|n| n.is_ascii_digit()) => (TokenKind::Symbol(c), 1),
            '#' => (
                TokenKind::Hex,
                1 + run(&rest[1..], |c| c.is_ascii_hexdigit()),
            ),
            '"' => {
                let Some(len) = rest[1..].find('"') else {
                    return Err(ParseError {
                        message: "this string has no closing quote".to_string(),
                        line,
                    });
                };
                let text = &rest[1..=len];
                tokens.push(Token {
                    kind: TokenKind::Str,
                    text,
                    line,
                });
                line += text.matches('\n').count();
                rest = &rest[len + 2..];
                continue;
            }
            '+' | '-' | '.' | '0'..='9' => (
                TokenKind::Number,
                1 + run(&rest[1..], |c| c.is_ascii_digit() || matches!(c, '.' | '_')),
            ),
            '@' => (TokenKind::AtWord, 1 + run(&rest[1..], is_name)),
            c if c.is_alphabetic() || c == '_' => (TokenKind::Ident, run(rest, is_name)),
            c => {
                return Err(ParseError {
                    message: format!("unexpected character `{}`", c.escape_default()),
                    line,
                });
            }
        };
        let (text, after) = rest.split_at(len);
        tokens.push(Token {
            kind,
            text: text.strip_prefix('@').unwrap_or(text),
            line,
        });
        rest = after;
    }
    Ok(tokens)
}

fn is_name(c: char) -> bool {
    c.is_alphanumeric() || matches!(c, '_' | '-')
}

/// Bytes at the start of `text` whose characters all satisfy `keep`.
fn run(text: &str, keep: impl Fn(char) -> bool) -> usize {
    text.find(|c| !keep(c)).unwrap_or(text.len())
}
