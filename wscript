# wscript
import os.path
import os
import json
import sys
import unicodedata

top = '.'
out = 'build'

def normalize_joke(joke):
    # Map common typographical characters to plain equivalents
    joke = joke.replace('\u2018', "'").replace('\u2019', "'")
    joke = joke.replace('\u201C', '"').replace('\u201D', '"')
    joke = joke.replace('\u2026', '...')
    joke = joke.replace('\u2013', '-')
    joke = joke.replace('\u2014', '--')
    joke = joke.replace('\u00AD', '')

    # Decompose accented characters to base letters (e.g., é -> e, ñ -> n)
    joke = ''.join(c for c in unicodedata.normalize('NFD', joke) if unicodedata.category(c) != 'Mn')
    return joke

def write_if_changed(filepath, content):
    if os.path.exists(filepath):
        with open(filepath, 'r', encoding='utf-8', newline='\n') as f:
            if f.read() == content:
                return
    with open(filepath, 'w', encoding='utf-8', newline='\n') as f:
        f.write(content)

def generate_jokes_assets():
    """
    Parses the jokes.txt file in the resources directory and generates
    the C header and the JavaScript array for PebbleKit JS.
    """
    source_path = os.path.join('resources', 'jokes.txt')

    if not os.path.exists(source_path):
        print(f"Error: Could not find '{source_path}'.")
        sys.exit(1)

    with open(source_path, 'r', encoding='utf-8') as f:
        lines = f.readlines()

    normalized_jokes = []
    for line in lines:
        joke = line.strip()
        if not joke:
            continue

        joke = normalize_joke(joke)

        if not all(ord(c) < 128 for c in joke):
            print(f"Error: Joke contains unhandled non-ASCII characters:\n'{joke}'")
            sys.exit(1)

        if len(joke.encode('utf-8')) > 500:
            print(f"Error: Joke exceeds safe buffer size ({len(joke.encode('utf-8'))} bytes):\n{joke[:50]}...")
            sys.exit(1)

        normalized_jokes.append(joke)

    if len(normalized_jokes) == 0:
        print(f"Error: No jokes found after parsing {source_path}.")
        sys.exit(1)

    os.makedirs('src/c', exist_ok=True)
    os.makedirs('src/pkjs', exist_ok=True)

    # 1. Overwrite resources/jokes.txt to ensure it is perfectly normalized and formatted
    offsets = []
    current_offset = 0
    txt_content = ""

    for j in normalized_jokes:
        offsets.append(current_offset)
        line_out = j + '\n'
        txt_content += line_out
        current_offset += len(line_out.encode('utf-8'))

    write_if_changed(source_path, txt_content)

    # 2. Generate src/c/jokes.h
    h_content = "/* Auto-generated during pebble build - DO NOT EDIT */\n"
    h_content += "#pragma once\n\n"
    h_content += f"#define NUM_BUILT_IN_JOKES {len(normalized_jokes)}\n\n"
    h_content += "static const uint32_t s_builtin_joke_offsets[] = {\n"
    h_content += "    " + ", ".join(map(str, offsets)) + "\n"
    h_content += "};\n"

    write_if_changed('src/c/jokes.h', h_content)

    # 3. Generate src/pkjs/jokes.js
    js_content = "/* Auto-generated during pebble build - DO NOT EDIT */\n"
    js_content += "module.exports = [\n"
    js_content += ",\n".join("    " + json.dumps(j) for j in normalized_jokes)
    js_content += "\n];\n"

    write_if_changed('src/pkjs/jokes.js', js_content)


HOLIDAY_DEFS = [
    ('christmas', 'CHRISTMAS'),
    ('thanksgiving', 'THANKSGIVING'),
    ('halloween', 'HALLOWEEN'),
    ('easter', 'EASTER'),
    ('st_patricks', 'ST_PATRICKS'),
    ('valentines', 'VALENTINES'),
    ('new_years', 'NEW_YEARS'),
    ('star_wars_day', 'STAR_WARS_DAY'),
    ('pi_day', 'PI_DAY'),
    ('fathers_day', 'FATHERS_DAY'),
]


def generate_holiday_assets():
    """
    Inspects resources/holidays/<holiday>.txt read-only (preserving manual edits)
    and auto-generates src/c/holiday_jokes.h and src/pkjs/holiday_jokes.js.
    """
    os.makedirs('src/c', exist_ok=True)
    os.makedirs('src/pkjs', exist_ok=True)

    holiday_data = {}
    for slug, upper in HOLIDAY_DEFS:
        path = os.path.join('resources', 'holidays', f'{slug}.txt')
        if not os.path.exists(path):
            print(f"Error: Could not find holiday resource '{path}'.")
            sys.exit(1)

        with open(path, 'rb') as f:
            raw_lines = f.readlines()

        offsets = []
        jokes = []
        byte_offset = 0

        for line_num, raw_line in enumerate(raw_lines, 1):
            stripped_bytes = raw_line.strip()
            if stripped_bytes:
                try:
                    decoded = stripped_bytes.decode('utf-8')
                except UnicodeDecodeError:
                    print(f"Error: {path}:{line_num} contains invalid UTF-8.")
                    sys.exit(1)

                if not all(ord(c) < 128 for c in decoded):
                    print(f"Error: {path}:{line_num} contains non-ASCII characters:\n'{decoded}'")
                    sys.exit(1)

                if len(stripped_bytes) > 500:
                    print(f"Error: {path}:{line_num} exceeds safe buffer size ({len(stripped_bytes)} bytes).")
                    sys.exit(1)

                if byte_offset > 65535:
                    print(f"Error: {path} exceeds 64KB offset limit at line {line_num}.")
                    sys.exit(1)

                offsets.append(byte_offset)
                jokes.append(decoded)

            byte_offset += len(raw_line)

        holiday_data[slug] = {
            'upper': upper,
            'offsets': offsets,
            'jokes': jokes,
        }

    # 1. Generate src/c/holiday_jokes.h
    h_lines = [
        "/* Auto-generated during pebble build - DO NOT EDIT */",
        "#pragma once",
        "#include <stdint.h>",
        "#include <stddef.h>",
        "",
        "typedef enum {",
        "    HOLIDAY_NONE = 0,",
    ]
    for slug, upper in HOLIDAY_DEFS:
        h_lines.append(f"    HOLIDAY_{upper},")
    h_lines.extend([
        "    HOLIDAY_COUNT",
        "} HolidayId;",
        "",
    ])

    total_holiday_jokes = 0
    holiday_bit_offsets = []
    for slug, upper in HOLIDAY_DEFS:
        count = len(holiday_data[slug]['jokes'])
        h_lines.append(f"#define NUM_HOLIDAY_JOKES_{upper} {count}")
        holiday_bit_offsets.append(total_holiday_jokes)
        total_holiday_jokes += count

    h_lines.append(f"#define TOTAL_HOLIDAY_JOKES {total_holiday_jokes}")
    h_lines.extend([
        "",
        "#if defined(HOLIDAY_JOKES_IMPL)",
        "static const uint16_t s_holiday_fav_bit_offsets[HOLIDAY_COUNT] = {",
        "    0, " + ", ".join(map(str, holiday_bit_offsets)),
        "};",
        "static const uint16_t s_holiday_fav_counts[HOLIDAY_COUNT] = {",
        "    0, " + ", ".join(str(len(holiday_data[slug]['jokes'])) for slug, _ in HOLIDAY_DEFS),
        "};",
        "#endif",
    ])

    h_lines.extend([
        "",
        "#if defined(HOLIDAY_JOKES_IMPL) && !defined(HOLIDAYS_HOST_TEST)",
        "#include <pebble.h>",
        "",
        "typedef struct {",
        "    uint32_t resource_id;",
        "    uint16_t count;",
        "    const uint16_t *offsets;",
        "} HolidayJokeBank;",
        "",
    ])

    for slug, upper in HOLIDAY_DEFS:
        offsets = holiday_data[slug]['offsets']
        if offsets:
            h_lines.append(f"static const uint16_t s_holiday_offsets_{slug}[] = {{")
            h_lines.append("    " + ", ".join(map(str, offsets)))
            h_lines.append("};")

    h_lines.extend([
        "",
        "static const HolidayJokeBank s_holiday_joke_banks[HOLIDAY_COUNT] = {",
        "    [HOLIDAY_NONE] = { 0, 0, NULL },",
    ])
    for slug, upper in HOLIDAY_DEFS:
        offsets = holiday_data[slug]['offsets']
        ptr = f"s_holiday_offsets_{slug}" if offsets else "NULL"
        h_lines.append(
            f"    [HOLIDAY_{upper}] = {{ RESOURCE_ID_HOLIDAY_JOKES_{upper}, NUM_HOLIDAY_JOKES_{upper}, {ptr} }},"
        )
    h_lines.extend([
        "};",
        "#endif",
        "",
    ])

    write_if_changed('src/c/holiday_jokes.h', "\n".join(h_lines))

    # 2. Generate src/pkjs/holiday_jokes.js
    js_lines = [
        "/* Auto-generated during pebble build - DO NOT EDIT */",
        "module.exports = {",
    ]
    for idx, (slug, _) in enumerate(HOLIDAY_DEFS):
        jokes = holiday_data[slug]['jokes']
        comma = "," if idx < len(HOLIDAY_DEFS) - 1 else ""
        js_lines.append(f"    {json.dumps(slug)}: [")
        for j_idx, j in enumerate(jokes):
            j_comma = "," if j_idx < len(jokes) - 1 else ""
            js_lines.append(f"        {json.dumps(j)}{j_comma}")
        js_lines.append(f"    ]{comma}")
    js_lines.append("};")
    js_lines.append("")

    write_if_changed('src/pkjs/holiday_jokes.js', "\n".join(js_lines))


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    ctx.load('pebble_sdk')


def build(ctx):
    generate_jokes_assets()
    generate_holiday_assets()

    ctx.load('pebble_sdk')

    build_worker = os.path.exists('worker_src')
    binaries = []

    cached_env = ctx.env
    for platform in ctx.env.TARGET_PLATFORMS:
        ctx.env = ctx.all_envs[platform]
        ctx.set_group(ctx.env.PLATFORM_NAME)
        app_elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
        ctx.pbl_build(source=ctx.path.ant_glob('src/c/**/*.c'), target=app_elf, bin_type='app')

        if build_worker:
            worker_elf = '{}/pebble-worker.elf'.format(ctx.env.BUILD_DIR)
            binaries.append({'platform': platform, 'app_elf': app_elf, 'worker_elf': worker_elf})
            ctx.pbl_build(source=ctx.path.ant_glob('worker_src/c/**/*.c'),
                          target=worker_elf,
                          bin_type='worker')
        else:
            binaries.append({'platform': platform, 'app_elf': app_elf})
    ctx.env = cached_env

    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=binaries,
                   js=ctx.path.ant_glob(['src/pkjs/**/*.js',
                                         'src/pkjs/**/*.json',
                                         'src/common/**/*.js']),
                   js_entry_file='src/pkjs/index.js')
