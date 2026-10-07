#
# This file is the default set of rules to compile a Pebble application.
#
# Feel free to customize this to your needs.
#
import os.path
import os
import re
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
    Parses the JavaScript joke array and generates the C header and raw text
    resource for the watchapp to use. Pre-calculates exact byte offsets to
    allow instant O(1) flash lookups on the watch.
    """
    js_path = 'src/pkjs/jokes.js' if os.path.exists('src/pkjs/jokes.js') else 'jokes.js'

    if not os.path.exists(js_path):
        return

    with open(js_path, 'r', encoding='utf-8') as f:
        content = f.read()

    match = re.search(r'module\.exports\s*=\s*\[(.*?)\];', content, re.DOTALL)
    if not match:
        print("Error: Could not parse module.exports array in jokes.js")
        sys.exit(1)

    jokes_raw = re.findall(r'"((?:[^"\\]|\\.)*)"', match.group(1))

    normalized_jokes = []
    for raw_str in jokes_raw:
        try:
            joke = json.loads('"' + raw_str + '"')

            if not joke.strip():
                print("Error: Empty joke found in jokes.js")
                sys.exit(1)
            if '\n' in joke:
                print(f"Error: Joke contains literal newline. Use '\\n' instead: {joke}")
                sys.exit(1)

            joke = normalize_joke(joke)

            if not all(ord(c) < 128 for c in joke):
                print(f"Error: Joke contains unhandled non-ASCII characters:\n'{joke}'")
                sys.exit(1)

            if len(joke.encode('utf-8')) > 500:
                print(f"Error: Joke exceeds safe buffer size ({len(joke.encode('utf-8'))} bytes):\n{joke[:50]}...")
                sys.exit(1)

            normalized_jokes.append(joke)
        except Exception as e:
            print(f"Error parsing joke string: {raw_str}\nException: {e}")
            sys.exit(1)

    if len(normalized_jokes) == 0:
        print("Error: No jokes found after parsing.")
        sys.exit(1)

    os.makedirs('resources', exist_ok=True)
    os.makedirs('src/c', exist_ok=True)

    offsets = []
    current_offset = 0
    txt_content = ""

    for j in normalized_jokes:
        offsets.append(current_offset)
        line = j + '\n'
        txt_content += line
        current_offset += len(line.encode('utf-8'))

    write_if_changed('resources/jokes.txt', txt_content)

    h_content = "/* Auto-generated during pebble build - DO NOT EDIT */\n"
    h_content += "#pragma once\n\n"
    h_content += f"#define NUM_BUILT_IN_JOKES {len(normalized_jokes)}\n\n"
    h_content += "static const uint32_t s_builtin_joke_offsets[] = {\n"
    h_content += "    " + ", ".join(map(str, offsets)) + "\n"
    h_content += "};\n"

    write_if_changed('src/c/jokes.h', h_content)


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    ctx.load('pebble_sdk')


def build(ctx):
    generate_jokes_assets()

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
