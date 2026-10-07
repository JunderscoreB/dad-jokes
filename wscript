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
