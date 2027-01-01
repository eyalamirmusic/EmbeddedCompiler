// Returns the #includes that a source starts with, a line for each, or an empty string.
// Between them can only be comments and empty lines. What follows anything else is left
// out, since it can depend on that: a #define for one.
export function getIncludes(source)
{
    const part = /\s+|\/\/.*|\/\*[^]*?\*\/|#[ \t]*include[ \t]*(<[^>\n]+>|"[^"\n]+")/y;
    const includes = [];

    for (let match = part.exec(source); match; match = part.exec(source))
        if (match[1])
            includes.push(`#include ${match[1]}\n`);

    return includes.join('');
}
