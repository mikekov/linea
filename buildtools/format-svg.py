#!/usr/bin/env python3
"""Reformat an XML/SVG file Inkscape-style: one attribute per line.

Layout rules (mirroring share/markers/markers.svg):
  - elements indent two spaces per depth
  - elements with 2+ attributes: each attribute on its own line at depth
    indent + three spaces; the tag closes on the last attribute's line
  - single-attribute elements keep the attribute inline
  - text-only chains (text > tspan) nest inline: the child opens right after
    the parent's '>' and the text plus closing tags follow on the same line
  - comments on their own line at depth indent
  - blank lines between elements are preserved (as a single blank line)

Namespace prefixes, attribute order and comments are preserved.

Usage: format-svg.py FILE [FILE...]   (rewrites in place)
"""

import sys
import xml.etree.ElementTree as ET


def escape_attr(value):
    return value.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;').replace('"', '&quot;')


def escape_text(value):
    return value.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def is_comment(elem):
    return not isinstance(elem.tag, str)


class QNameMapper:
    """Maps ElementTree's {uri}local notation back to prefix:local names."""

    def __init__(self, namespaces):
        # uri -> prefix; the default namespace ('' prefix) serializes bare.
        # Several prefixes can map to one uri (e.g. both xmlns and xmlns:svg
        # for the svg namespace) — prefer the default ('') prefix.
        self._for_uri = {}
        for prefix, uri in namespaces.items():
            if uri not in self._for_uri or prefix == '':
                self._for_uri[uri] = prefix
        # the xml prefix is implicit in XML and never reported by start-ns
        self._for_uri['http://www.w3.org/XML/1998/namespace'] = 'xml'

    def __call__(self, name):
        if not name.startswith('{'):
            return name
        uri, _, local = name[1:].partition('}')
        prefix = self._for_uri.get(uri)
        if prefix is None:
            # unregistered namespace — shouldn't happen since we collect all
            return local
        return local if prefix == '' else f'{prefix}:{local}'


def collect_namespaces(path):
    namespaces = {}
    for _event, ns in ET.iterparse(path, events=('start-ns',)):
        prefix, uri = ns
        if prefix not in namespaces:
            namespaces[prefix] = uri
    return namespaces


def write_element(out, elem, depth, qname, inline=False):
    """Serialize elem. When inline is true, the opening '<' is written without
    a leading newline/indent (continuation of the parent's line)."""
    indent = '  ' * depth
    attr_indent = indent + '   '

    if is_comment(elem):
        out.write(('' if inline else indent) + '<!--' + (elem.text or '') + '-->')
        return

    tag = qname(elem.tag)
    out.write(('' if inline else indent) + '<' + tag)

    attrs = [(qname(key), value) for key, value in elem.attrib.items()]
    if len(attrs) == 1:
        key, value = attrs[0]
        out.write(f' {key}="{escape_attr(value)}"')
    elif attrs:
        for key, value in attrs:
            out.write(f'\n{attr_indent}{key}="{escape_attr(value)}"')

    children = list(elem)
    text = (elem.text or '').strip()

    if not children and not text:
        out.write(' />')
        return

    if not children:
        # text leaf: content and closing tag inline
        out.write('>' + escape_text(text) + f'</{tag}>')
        return

    out.write('>')

    # Inline chain: a single element child which is itself a text leaf
    # (the text > tspan pattern) — the child opens on the same line.
    chain = (
        len(children) == 1
        and not is_comment(children[0])
        and not list(children[0])
        and (children[0].text or '').strip()
    )
    # A blank line between siblings (i.e. \n\n in the gap whitespace) is a
    # deliberate group separator and survives; all other gap whitespace is
    # regenerated from depth.
    gap = elem.text or ''
    for child in children:
        if chain:
            write_element(out, child, depth + 1, qname, inline=True)
        else:
            out.write('\n\n' if '\n\n' in gap else '\n')
            write_element(out, child, depth + 1, qname)
        gap = child.tail or ''
    if chain:
        out.write(f'</{tag}>')
    else:
        out.write('\n' + indent + f'</{tag}>')


def format_file(path):
    namespaces = collect_namespaces(path)
    qname = QNameMapper(namespaces)

    parser = ET.XMLParser(target=ET.TreeBuilder(insert_comments=True))
    tree = ET.parse(path, parser=parser)
    root = tree.getroot()

    # The parser consumes xmlns declarations instead of exposing them as
    # attributes — re-inject them on the root or the output would use
    # prefixes without declaring them.
    for prefix, uri in namespaces.items():
        root.attrib[f'xmlns:{prefix}' if prefix else 'xmlns'] = uri

    # Keep the original declaration if present, else a sane default.
    with open(path, encoding='utf-8') as handle:
        first = handle.readline()
    declaration = first.strip() if first.startswith('<?xml') else '<?xml version="1.0" encoding="UTF-8"?>'

    import io
    out = io.StringIO()
    out.write(declaration + '\n')
    write_element(out, root, 0, qname)
    out.write('\n')

    with open(path, 'w', encoding='utf-8') as handle:
        handle.write(out.getvalue())


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for filename in sys.argv[1:]:
        format_file(filename)
