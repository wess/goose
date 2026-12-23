"""Lower Elixir-style pipe expressions in a C source file."""

import re
import sys
from pathlib import Path


TOKEN = re.compile(
    r"(?P<directive>^[ \t]*\#(?:\\\r?\n|[^\r\n])*)"
    r"|(?P<trivia>[^\S\r\n]+|\r?\n|\r|//(?:\\\r?\n|[^\r\n])*|(?s:/\*.*?\*/))"
    r"""|"(?:\\(?:\r?\n|.)|[^"\\])*"|'(?:\\(?:\r?\n|.)|[^'\\])*'"""
    r"|(?P<name>[a-zA-Z_]\w*)"
    r"|\|>|>>=|<<=|[-+*/%&|^]=|[!=<>]=|&&|\|\||.",
    re.MULTILINE,
)
OPENING = {")": "(", "]": "[", "}": "{"}
ASSIGNMENTS = {"=", "+=", "-=", "*=", "/=", "%=", "<<=", ">>=", "&=", "^=", "|="}
BOUNDARY = {"return", "case", "else", "do", ";", ",", "{", "}", "?",
            ":", "(", "["} | ASSIGNMENTS
AFTER_CALL = {"|>", ";", ",", ")", "]", "}", "?", ":"}
CONTROL = {"if", "while", "for", "switch"}


def groups(tokens):
    stack = []
    pairs = {}
    for index, token in enumerate(tokens):
        if token[0] in OPENING.values():
            stack.append(index)
        elif token[0] in OPENING and stack and tokens[stack[-1]][0] == OPENING[token[0]]:
            start = stack.pop()
            pairs[start] = index
            pairs[index] = start
    return pairs


def left_start(tokens, pipe, pairs):
    index = pipe - 1
    while index >= 0:
        token = tokens[index]
        if token[0] in BOUNDARY or token.lastgroup == "directive":
            break
        if token[0] in {")", "]"}:
            if index not in pairs:
                break
            start = pairs[index]
            if start > 0 and tokens[start - 1][0] in CONTROL:
                break
            index = start
        index -= 1
    return index + 1


def trivia_between(source, left, right):
    trivia = source[left.end():right.start()]
    return trivia if trivia.strip(" \t") else ""


def rewrite_pipe(source, tokens, pipe):
    operator = tokens[pipe]
    line = source.count("\n", 0, operator.start()) + 1
    pairs = groups(tokens)
    first = left_start(tokens, pipe, pairs)
    if first == pipe:
        raise ValueError(f"{line}: expected an expression before '|>'")

    if (pipe + 2 >= len(tokens) or tokens[pipe + 1].lastgroup != "name"
            or tokens[pipe + 2][0] != "(" or pipe + 2 not in pairs):
        raise ValueError(f"{line}: expected a function call after '|>'")
    callee, opening = tokens[pipe + 1:pipe + 3]
    close_index = pairs[pipe + 2]
    closing = tokens[close_index]
    if close_index + 1 < len(tokens):
        following = tokens[close_index + 1]
        if following[0] not in AFTER_CALL and following.lastgroup != "directive":
            raise ValueError(f"{line}: parenthesize the pipeline before this token")

    start = tokens[first].start()
    left = source[start:tokens[pipe - 1].end()]
    arguments = source[opening.end():closing.start()]
    before_call = trivia_between(source, operator, callee)
    before_pipe = trivia_between(source, tokens[pipe - 1], operator)
    comma = ""
    if close_index > pipe + 3:
        comma = "," if arguments[0].isspace() else ", "
    replacement = (before_call + source[callee.start():opening.end()] + before_pipe
                   + left + comma + arguments + ")")
    return source[:start] + replacement + source[closing.end():]


def lower(source):
    while True:
        tokens = [token for token in TOKEN.finditer(source) if token.lastgroup != "trivia"]
        pipe = next((i for i, token in enumerate(tokens) if token[0] == "|>"), None)
        if pipe is None:
            return source
        source = rewrite_pipe(source, tokens, pipe)


def main():
    if len(sys.argv) != 2:
        print("usage: cpipe.py INPUT", file=sys.stderr)
        return 2
    path = sys.argv[1]
    try:
        source = Path(path).read_bytes().decode("utf-8", "surrogateescape")
        output = lower(source)
    except (OSError, ValueError) as error:
        print(f"{path}:{error}", file=sys.stderr)
        return 1
    quoted_path = path.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    sys.stdout.buffer.write(f'#line 1 "{quoted_path}"\n{output}'.encode(
        "utf-8", "surrogateescape"
    ))
    return 0


if __name__ == "__main__":
    sys.exit(main())
