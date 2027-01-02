// Splits a source after the #includes that it starts with. Between them can only be comments
// and empty lines. What follows anything else is left out, since it can depend on that: a
// #define for one.
//
// Returns:
// - includes: those #includes, a line for each, or an empty string.
// - rest: the source with spaces in their place, so that all else stays where it is.
export function splitIncludes(source)
{
    const part = /\s+|\/\/.*|\/\*[^]*?\*\/|#[ \t]*include[ \t]*(<[^>\n]+>|"[^"\n]+")/y;
    const includes = [];
    let rest = '';
    let end = 0;

    for (let match = part.exec(source); match; match = part.exec(source))
    {
        if (match[1])
            includes.push(`#include ${match[1]}\n`);

        rest += match[1] ? ' '.repeat(match[0].length) : match[0];
        end = part.lastIndex;
    }

    return {includes: includes.join(''), rest: rest + source.slice(end)};
}
