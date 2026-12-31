#!/usr/bin/env python3
"""Generate the offline editor catalog from source. Python 3, standard library only."""
import argparse
import ast
import copy
import hashlib
import json
import operator
import re
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
OUT = ROOT / 'html/console/editor'
SUFFIXES = {'.h', '.hpp', '.hh', '.cpp', '.cc', '.cxx'}
MISSING = object()
TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/')


def uncomment(text):
    return TOKEN.sub(lambda m: re.sub(r'[^\n]', ' ', m[0]) if m[0].startswith(('/', '/*')) else m[0], text)


def closing(text, pos, left='{', right='}'):
    depth, quote, escape = 0, None, False
    for i in range(pos, len(text)):
        c = text[i]
        if quote:
            if escape:
                escape = False
            elif c == '\\':
                escape = True
            elif c == quote:
                quote = None
        elif c in ('"', "'"):
            quote = c
        elif c == left:
            depth += 1
        elif c == right:
            depth -= 1
            if depth == 0:
                return i
    raise ValueError('Unbalanced source delimiter')


def split_args(text):
    result, start, stack, quote, escape = [], 0, [], None, False
    for i, c in enumerate(text):
        if quote:
            if escape:
                escape = False
            elif c == '\\':
                escape = True
            elif c == quote:
                quote = None
        elif c in ('"', "'"):
            quote = c
        elif c in '([{':
            stack.append(c)
        elif c in ')]}':
            if stack:
                stack.pop()
        elif c == ',' and not stack:
            result.append(text[start:i].strip())
            start = i + 1
    result.append(text[start:].strip())
    return result


def source_ref(path, text, offset):
    return f'{path}:{text.count(chr(10), 0, offset) + 1}'


def literal(expr, constants, seen=()):
    expr = expr.strip()
    if expr in ('true', 'false'):
        return expr == 'true'
    if expr.startswith('"') and expr.endswith('"'):
        try:
            return json.loads(expr)
        except ValueError:
            return MISSING
    if expr in constants and expr not in seen:
        return literal(constants[expr], constants, seen + (expr,))
    vector = re.fullmatch(r'(?:Eigen::)?(?:Vector\w+|vec\w+)\s*[({](.*)[)}]', expr, re.S)
    if vector or (expr.startswith('{') and expr.endswith('}')):
        parts = split_args(vector[1] if vector else expr[1:-1])
        values = [literal(p, constants, seen) for p in parts if p]
        return values if all(v is not MISSING for v in values) else MISSING
    # Numeric C++ suffixes, simple arithmetic and named constants only; no eval().
    normalized = re.sub(r'(?<=\d)[uUlLfF]+\b', '', expr)
    try:
        tree = ast.parse(normalized, mode='eval')
        ops = {ast.Add: operator.add, ast.Sub: operator.sub, ast.Mult: operator.mul,
               ast.Div: operator.truediv, ast.FloorDiv: operator.floordiv,
               ast.LShift: operator.lshift, ast.RShift: operator.rshift,
               ast.BitOr: operator.or_, ast.BitAnd: operator.and_}
        def visit(n):
            if isinstance(n, ast.Constant) and isinstance(n.value, (int, float)):
                return n.value
            if isinstance(n, ast.Name) and n.id in constants and n.id not in seen:
                return literal(constants[n.id], constants, seen + (n.id,))
            if isinstance(n, ast.UnaryOp) and isinstance(n.op, (ast.USub, ast.UAdd)):
                v = visit(n.operand)
                return -v if isinstance(n.op, ast.USub) else v
            if isinstance(n, ast.BinOp) and type(n.op) in ops:
                return ops[type(n.op)](visit(n.left), visit(n.right))
            raise ValueError()
        value = visit(tree.body)
        if isinstance(value, (int, float)) and abs(value) <= 9007199254740991:
            return value
    except (ValueError, SyntaxError, TypeError, ZeroDivisionError, OverflowError):
        pass
    return MISSING


def initializer_literal(expr, constants, lookup, seen=()):
    value = literal(expr, constants)
    if value is not MISSING:
        return value
    # Config readers may copy an initialized member through a local variable.
    # Follow simple initializer aliases only; arbitrary C++ stays unresolved.
    name = expr.strip()
    if not re.fullmatch(r'\w+', name) or name in seen:
        return MISSING
    initializer = lookup(name)
    if initializer is None:
        return MISSING
    return initializer_literal(initializer, constants, lookup, seen + (name,))


def infer_type(cpp_type, variable, key, template=''):
    cpp_type = cpp_type.replace('std::', '').strip()
    if re.search(r'vector\s*<|array\s*<|Vector\d|vec\d|\[', cpp_type):
        return 'array', 'declaration'
    if 'map<' in cpp_type or 'map <' in cpp_type:
        return 'json', 'declaration'
    if 'optional<' in cpp_type:
        return infer_type(cpp_type[cpp_type.index('<') + 1:-1], variable, key, template)
    if re.search(r'\bbool\b', cpp_type):
        return 'boolean', 'declaration'
    if re.search(r'\bstring\b|char\s*\*', cpp_type):
        return 'string', 'declaration'
    if re.search(r'\b(?:int|uint\d+_t|int\d+_t|unsigned|long|short|size_t|uchar|BYTE)\b', cpp_type):
        return 'integer', 'declaration'
    if re.search(r'\b(?:float|double)\b', cpp_type):
        return 'number', 'declaration'
    if cpp_type == 'json':
        return 'json', 'declaration'
    if template and not re.search(r'\.(?:x|y|z|w)\(\)|\[', variable):
        return 'array', 'jKv-vector-overload'
    if key.startswith('d_'):
        # A scalar DataObject link is resolved by the lookup pass.
        return 'json', 'unresolved'
    if key.startswith('w_') or key == '_PCtransform':
        return 'string', 'key-convention'
    if re.match(r'b[A-Z]', key):
        return 'boolean', 'key-convention'
    if re.match(r'v[A-Z]', key):
        return 'array', 'key-convention'
    return 'json', 'unresolved'


def expression_text(expr):
    # Source wrapping should not change catalog expressions for
    # string lists or nested pointer casts.
    expr = re.sub(r'(?<=,)[ \t]*\n\s*(?=")', ' ', expr)
    return re.sub(r'(?<=\()[ \t]*\n\s*(?=static_cast<)', '', expr)


def declarations(text):
    result = {}
    pattern = r'(?:^|(?<=[;{}]))\s*(?:static\s+|const\s+|constexpr\s+|mutable\s+)*((?:unsigned\s+|signed\s+)?[\w:]+(?:\s*<[^;{}]+?>)?\s*\*?)\s*(\w+(?:\s*\[[^\]]*\])?\s*(?:(?:=|\{)[^;]+)?(?:,[^;]+)?);'
    for m in re.finditer(pattern, text, re.M):
        if m[1].strip() in ('return', 'delete', 'throw', 'using', 'typedef', 'break', 'continue'):
            continue
        for item in split_args(m[2]):
            declaration = re.fullmatch(r'(\w+)\s*(\[[^\]]*\])?\s*(?:=\s*(.*)|(\{.*\}))?', item, re.S)
            if declaration:
                result[declaration[1]] = {'cppType': m[1].strip() + (declaration[2] or ''), 'expr': declaration[3] or declaration[4]}
    return result


def extract_methods(text, path):
    methods = []
    pattern = r'\b(\w+)::(~?\w+)\s*\([^;{}]*\)\s*(?:const\s*)?(?::[^{};]+)?\s*\{'
    for m in re.finditer(pattern, text):
        p = m.end() - 1
        end = closing(text, p)
        methods.append({'class': m[1], 'name': m[2], 'body': text[p+1:end], 'offset': p+1,
                        'source': source_ref(path, text, m.start()), 'file': path, 'full': text})
    return methods


def registration(text):
    stack, result = [], {}
    for line in text.splitlines():
        directive = re.match(r'\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b\s*(.*)', line)
        if directive:
            op, condition = directive.groups()
            if op in ('if', 'ifdef', 'ifndef'):
                stack.append((op + ' ' + condition).strip())
            elif op in ('else', 'elif') and stack:
                stack[-1] = op + (' ' + condition if condition else '')
            elif op == 'endif' and stack:
                stack.pop()
        for m in re.finditer(r'\bADD_(?:MODULE|DATA_STREAM)\(\s*(\w+)\s*\)', line):
            result.setdefault(m[1], []).append(list(stack))
    return result


# Keep controls and data ports in their published display order across role prefixes.
PORT_AND_CONTROL_ORDER = (
    'd_BBoxStreamIn', 'd_BBoxStreamOut', 'd_BBoxStreamTrackIn',
    'd_BytePacketStreamIn', 'd_BytePacketStreamOut', 'c',
    'd_CANFrameStreamIn', 'd_CANFrameStreamOut', 'd',
    'd_RGBFrameDepthIn', 'd_RGBFrameDepthOut', 'dSdnLev',
    'dSdnMethod', 'dTdnLev', 'dTdnMethod',
    'fps', 'gSdnLev', 'gSdnMethod',
    'gTdnLev', 'gTdnMethod', 'i',
    'id', 'd_IMUStreamIn', 'd_IMUStreamOut',
    'd_RGBFrameIROut', 'iMax', 'd_LineFrameIn',
    'd_MavlinkStreamIn', 'd_MavlinkStreamOut', 'p',
    'd_PCLFrameIn', 'd_PCLFrameOut', 'd_PCLFrameSourceIn',
    'd_PCLFrameTargetIn', 'd_PCLMapIn', 'd_PCLMapOut',
    'd_PCLStreamOut', 'pidAlt', 'pidPitch',
    'pidRoll', 'pidYaw', 'd_RGBDFrameOut',
    'd_RGBDFrameAlignedToDepthOut', 'd_RGBDFrameAlignedToRGBOut', 'd_RGBFrameIn',
    'd_RGBFrameMaskIn', 'd_RGBFrameOut', 'rtcmMsg',
    'd_RadarObjStreamOut', 'sn',
)
DISPLAY_INDEX = {key: i for i, key in enumerate(PORT_AND_CONTROL_ORDER)}


def field_order(key, owner):
    # Position and current were already regular lower-case actuator controls.
    if key in ('p', 'c') and owner == 'w_ActuatorBase':
        return (2, key)
    if key in DISPLAY_INDEX:
        return (0, DISPLAY_INDEX[key])
    if key.startswith('OB_'):
        return (0, DISPLAY_INDEX['d_PCLFrameIn'] - 0.5, key)
    if key.startswith('w_'):
        return (1, key)
    if key == 'd_PCLFrameVectorIn':
        return (2, 'vPCL')
    return (2, key)


def class_order(name):
    # The EBYTE implementation precedes the base in the I/O palette.
    if name == 'w_ADIOEBYTE':
        return (0, 'adio')
    return (0, name[2:].lower()) if name.startswith('w_') else (1, name.lower())


def generate():
    paths = sorted(p for p in (ROOT / 'src').rglob('*') if p.suffix in SUFFIXES and 'Dependencies' not in p.relative_to(ROOT).parts)
    files = {str(p.relative_to(ROOT)): uncomment(p.read_text(errors='replace')) for p in paths}
    constants = {}
    for text in files.values():
        constants.update(dict(re.findall(r'^[ \t]*#define[ \t]+(\w+)[ \t]+([^\n\\]+)', text, re.M)))
        constants.update(dict(re.findall(r'\b(?:const|constexpr)\s+(?:int|long|float|double|uint\d+_t)\s+(\w+)\s*=\s*([^;]+);', text)))
    classes, records, all_methods = {}, {}, []
    variants = {}
    for path, text in files.items():
        for m in re.finditer(r'(?<!enum )\b(class|struct)\s+(\w+)\s*(?:final\s*)?(?::([^;{}]+))?\s*\{', text):
            if re.search(r'\benum\s*$', text[max(0,m.start()-10):m.start()]):
                continue
            end = closing(text, m.end()-1)
            body = text[m.end():end]
            bases = [re.sub(r'\b(?:public|protected|private|virtual)\s+', '', b).strip().split('<')[0] for b in (m[3] or '').split(',') if b.strip()]
            record = {'name':m[2], 'category':str(Path(path).parent.relative_to('src')), 'source':source_ref(path,text,m.start()),
                      'baseClasses':bases, 'parameters':[], 'dependencies':[], 'containers':[], 'diagnostics':[],
                      '_members':declarations(body), '_methods':[], '_embedded':[], '_defaultOverrides':{}}
            if m[1] == 'class':
                variants.setdefault(m[2],[]).append({'source':record['source'],'category':record['category']})
                classes[m[2]] = record
                records[m[2]] = record
            elif m[2] not in classes:
                records[m[2]] = record
        all_methods.extend(extract_methods(text, path))
    for method in all_methods:
        if method['class'] in records:
            records[method['class']]['_methods'].append(method)
    registered = registration(files['src/Instance/Modules.cpp'])
    data_registered = registration(files['src/Instance/DataObjects.cpp'])
    registered.update(data_registered)
    missing_registered = sorted(set(registered) - set(classes))
    # Scalar and vector constructors can establish defaults after in-class initializers.
    for name, record in records.items():
        for method in record['_methods']:
            if method['name'] != name:
                continue
            for m in re.finditer(r'\b(m_\w+)\s*=\s*([^;]+);', method['body']):
                record['_defaultOverrides'][m[1]]=m[2]
                if m[1] in record['_members']:
                    record['_members'][m[1]]['expr'] = m[2]

    def symbol(record, variable, local):
        cast = re.match(r'(?:reinterpret_cast|static_cast)\s*<\s*(int|float|double|bool)\s*&?\s*>\s*\(',variable)
        if cast:
            return {'cppType':cast[1]}
        parts = re.split(r'\.|->', variable.strip())
        first = re.sub(r'\[.*|\(.*', '', parts[0])
        entry = local.get(first)
        def member(r, key, seen=()):
            if key in r['_members']:
                return r['_members'][key]
            for base in r['baseClasses']:
                if base in records and base not in seen:
                    found = member(records[base], key, seen+(base,))
                    if found:
                        return found
        entry = entry or member(record, first) or {}
        for part in parts[1:]:
            if re.match(r'[xyzw]\(', part):
                return {'cppType':'int' if entry.get('cppType','').endswith('i') else 'float'}
            nested = records.get(entry.get('cppType','').replace('const ', '').replace('*','').strip())
            entry = member(nested, part) if nested else {}
            entry = entry or {}
        return entry

    audit = Counter()
    for name, record in records.items():
        for method in record['_methods']:
            if method['name'] not in ('loadConfig', 'link'):
                continue
            body = method['body']
            local = declarations(body)
            # Input links share a scratch string. Resolve their type from the
            # instance lookup when an input assignment supplies the binding.
            input_bindings = re.findall(
                r'(?m)^\s*(m_\w+in)\s*=\s*([^;]+);', body) if method['name'] == 'link' else []
            aliases = {'m_pJ': []}
            values, iterators, vector_items = {}, {}, {}
            events = []
            # Statements create aliases in source order, including embedded JSON objects.
            for m in re.finditer(r'\b(?:const\s+)?(?:json|auto)\s*[*&]?\s*(\w+)\s*=\s*([^;]+);', body):
                events.append((m.start(), 'alias', m))
            for m in re.finditer(r'\b(?:auto\s+)?(\w+)\s*=\s*(\w+)\.begin\s*\(', body):
                events.append((m.start(), 'iterator', m))
            for m in re.finditer(r'for\s*\(\s*(?:const\s+)?(?:[\w:]+(?:<[^>]+>)?)\s*[*&]?\s*(\w+)\s*:\s*(\w+)\s*\)', body):
                events.append((m.start(), 'range', m))
            for m in re.finditer(r'\bjKv(?:<([^>]+)>)?\s*\(', body):
                events.append((m.start(), 'read', m))
            for m in re.finditer(r'\bfind(?:Module|DataObject)\s*\(', body):
                events.append((m.start(), 'dependency', m))
            def resolve(expr):
                expr = expr.strip()
                while expr.startswith('(') and closing(expr,0,'(',')') == len(expr)-1:
                    expr = expr[1:-1].strip()
                expr = expr.lstrip('*&')
                if expr in aliases:
                    return aliases[expr]
                access = re.fullmatch(r'(\w+)(?:\[([^]]+)\]|\.at\(([^)]+)\))', expr)
                if access and access[1] in aliases:
                    part = access[2] or access[3]
                    return aliases[access[1]] + ([json.loads(part)] if part.startswith('"') else ['*'])
                access = re.fullmatch(r'\(\*(\w+)\)\[([^]]+)\]', expr)
                if access and access[1] in aliases:
                    return aliases[access[1]] + ['*']
                value = re.fullmatch(r'(\w+)\.value\(\)', expr)
                if value and value[1] in iterators:
                    return iterators[value[1]] + ['*']
                return None
            def ref(pos):
                return source_ref(method['file'], method['full'], method['offset']+pos)
            for pos, kind, m in sorted(events, key=lambda e:e[0]):
                if kind == 'iterator':
                    if m[2] in aliases:
                        iterators[m[1]] = aliases[m[2]]
                elif kind == 'range':
                    if m[2] in aliases:
                        aliases[m[1]] = aliases[m[2]] + ['*']
                    elif m[2] in values:
                        vector_items[m[1]] = values[m[2]]
                elif kind == 'alias':
                    var, expr = m[1], m[2].strip()
                    key = re.match(r'jK\s*\(\s*([^,]+),\s*"([^"]+)"\s*\)', expr)
                    if key:
                        parent = resolve(key[1])
                        if parent is not None:
                            path = parent+[key[2]]
                            aliases[var] = path
                            checks = re.findall(r'\b'+re.escape(var)+r'\s*(?:->|\.)\s*is_(object|array)\s*\(', body)
                            type_ = checks[0] if checks else 'json'
                            record['parameters'].append({'path':path,'type':type_,'declaredIn':name,'source':ref(pos)})
                            if checks:
                                record['containers'].append({'path':path,'type':type_})
                    else:
                        path = resolve(expr)
                        if path is not None:
                            aliases[var] = path
                elif kind == 'read':
                    audit['configReads'] += 1
                    start = m.end()-1
                    args = split_args(body[start+1:closing(body,start,'(',')')])
                    if len(args) < 3 or not re.fullmatch(r'"[^"]+"', args[1]):
                        record['diagnostics'].append({'source':ref(pos),'kind':'dynamic-key','expression':body[m.start():closing(body,start,'(',')')+1]})
                        audit['unresolvedReads'] += 1
                        continue
                    parent = resolve(args[0])
                    if parent is None:
                        record['diagnostics'].append({'source':ref(pos),'kind':'unresolved-json-alias','expression':args[0],'key':json.loads(args[1])})
                        audit['unresolvedReads'] += 1
                        continue
                    key, variable = json.loads(args[1]), args[2]
                    path = parent+[key]
                    values[variable] = path
                    sym = copy.copy(symbol(record, variable, local))
                    if variable == 'instanceName' and input_bindings:
                        sym = {}
                        # These module links publish the input pointer's initializer
                        # and its name minus the last letter as cppType. Preserve
                        # those source-derived metadata fields on regeneration.
                        if (name, key) in {
                            ('w_DDSM', 'w_SerialPort'),
                            ('w_APMavFollow', 'w_TrackerBase'),
                            ('w_PCRegistGlobal', '_PCtransform'),
                            ('w_PCRegistICP', '_PCtransform'),
                        }:
                            member, expression = input_bindings[-1]
                            sym = {'cppType': member[:-1], 'expr': expression}
                    preceding=list(re.finditer(r'(?<![\w.])'+re.escape(variable)+r'\s*=\s*([^;]+);',body[:pos]))
                    if preceding:
                        sym['expr']=preceding[-1][1]
                    # Keep the mount defaults as one expression group in the catalog.
                    # Only the last component has a standalone numeric default in the editor.
                    if name == 'w_APMavFollow' and parent == ['mount'] and key in ('pitch', 'roll'):
                        for axis in (('roll', 'yaw') if key == 'pitch' else ('yaw',)):
                            sym['expr'] += f", {axis} = {local[axis]['expr'].strip()}"
                    type_, evidence = infer_type(sym.get('cppType',''), variable, key, m[1] or '')
                    parameter = {'path':path,'type':type_,'declaredIn':name,'source':ref(pos),'typeEvidence':evidence,'cppVariable':variable}
                    if sym.get('cppType'):
                        parameter['cppType'] = sym['cppType']
                    if sym.get('expr'):
                        default = initializer_literal(sym['expr'], constants,
                                                      lambda name: symbol(record, name, local).get('expr'))
                        if default is not MISSING and type_ != 'json':
                            parameter['default'] = bool(default) if type_=='boolean' else int(default) if type_=='integer' and isinstance(default,(int,float)) else default
                        else:
                            parameter['defaultExpression'] = expression_text(sym['expr'].strip())
                    record['parameters'].append(parameter)
                    audit['resolvedReads'] += 1
                elif kind == 'dependency':
                    audit['moduleLookups'] += 1
                    start = m.end()-1
                    arg = body[start+1:closing(body,start,'(',')')].strip()
                    path = vector_items.get(arg) or values.get(arg)
                    if not path:
                        record['diagnostics'].append({'source':ref(pos),'kind':'unresolved-module-reference','expression':arg})
                        audit['unresolvedLookups'] += 1
                        continue
                    statement_start = body.rfind(';',0,pos)+1
                    statement_end = body.find(';',pos)
                    statement = body[statement_start:statement_end]
                    casts = re.findall(r'(?:dynamic_cast|static_cast)\s*<\s*(\w+)\s*\*', statement)
                    casts += re.findall(r'\(\s*(\w+)\s*\*\s*\)', statement)
                    target = next((c for c in casts if c not in ('Base', 'd_DataObjBase')), casts[0] if casts else 'Base')
                    if target == 'Base' and path[-1] in records:
                        target = path[-1]
                    elif target == 'Base' and path[-1].startswith('v') and 'w_'+path[-1][1:] in records:
                        target = 'w_'+path[-1][1:]
                    # A subsequent dynamic_cast refines the generic Base lookup.
                    if target == 'Base':
                        next_cast = re.search(r'dynamic_cast\s*<\s*(\w+)\s*\*',body[statement_end:statement_end+1400])
                        if next_cast:
                            target = next_cast[1]
                    target_kind = 'dataObject' if m[0].startswith('findDataObject') else 'module'
                    dep = {'path':path,'targetClass':target,'targetKind':target_kind,'multiple':arg in vector_items,'declaredIn':name,'source':ref(pos)}
                    tail=body[statement_end+1:body.find(';',statement_end+1)+1]
                    # A guard on a supplied name (or a feature flag) makes the
                    # reference conditional, not an unconditionally required link.
                    unconditional = re.match(r'\s*(?:NULL_F\(\s*\w+\s*\)|IF_Le_F\(\s*!\s*\w+\s*,)',tail)
                    if not dep['multiple'] and '*' not in path and unconditional:
                        dep['required']=True
                    record['dependencies'].append(dep)
                    audit['resolvedLookups'] += 1
            for m in re.finditer(r'\bcreateThread\s*\(',body):
                start = m.end()-1
                args = split_args(body[start+1:closing(body,start,'(',')')])
                child = re.fullmatch(r'jK\s*\(\s*([^,]+),\s*"([^"]+)"\s*\)',args[0])
                if child:
                    parent = resolve(child[1])
                    path = parent+[child[2]] if parent is not None else None
                else:
                    path = resolve(args[0])
                if path is not None:
                    record['_embedded'].append((path, 'w_Thread'))
                    record['containers'].append({'path':path,'type':'object'})

    # Audited adapters for composed/dynamic readers that are not simple jKv aliases.
    adapters(records, files, constants, symbol)
    flattened = {}
    def flatten(name, trail=()):
        if name in flattened:
            return flattened[name]
        if name in trail:
            raise ValueError('Inheritance cycle: '+name)
        own = records[name]
        result = {k:copy.deepcopy(v) for k,v in own.items() if not k.startswith('_')}
        for field in ('parameters','dependencies','containers'):
            entries = {}
            for base in own['baseClasses']:
                if base in records:
                    for item in flatten(base,trail+(name,))[field]:
                        entries[tuple(item['path'])] = copy.deepcopy(item)
            # RealSense replaces the camera readers with its validated
            # configValues catalog, but still inherits the RGBD link method.
            if name == 'w_RealSense' and field == 'parameters':
                link_paths = {tuple(d['path']) for d in flatten('w_RGBDBase')['dependencies']}
                entries = {path:item for path,item in entries.items()
                           if item['declaredIn'] not in ('w_RGBBase','w_RGBDBase') or path in link_paths}
            for prefix, embedded in own['_embedded']:
                for item in flatten(embedded,trail+(name,))[field]:
                    if item['path'] in (['name'],['class'],['bON']):
                        continue
                    item = copy.deepcopy(item)
                    item['path'] = prefix+item['path']
                    item['embeddedClass'] = embedded
                    entries[tuple(item['path'])] = item
            # Explicit parent settings (e.g. IMU stream FPS=30) take precedence
            # over generic embedded thread defaults.
            for item in own[field]:
                entries[tuple(item['path'])] = copy.deepcopy(item)
            result[field] = sorted(entries.values(),key=lambda i:tuple(field_order(key, i.get('declaredIn')) for key in i['path']))
        for parameter in result['parameters']:
            variable=parameter.get('cppVariable')
            if variable in own['_defaultOverrides']:
                expression=own['_defaultOverrides'][variable]
                parameter.pop('default',None)
                value=literal(expression,constants)
                if value is not MISSING:
                    parameter['default']=bool(value) if parameter['type']=='boolean' else value
                    parameter.pop('defaultExpression',None)
                else:
                    parameter['defaultExpression'] = expression_text(expression)
        if len(variants.get(name,[]))>1:
            result['declarations']=variants[name]
        result['creatable'] = name in registered
        if result['creatable']:
            result['instanceKind'] = 'dataObject' if name in data_registered else 'module'
        result['buildConditions'] = registered.get(name,[])
        result['configurable'] = bool(result['parameters'] or result['dependencies'])
        flattened[name] = result
        return result
    catalog = [flatten(name) for name in sorted(classes,key=lambda n:(classes[n]['category'],class_order(n)))]
    for entry in catalog:
        # Audited link override: this detector bypasses w_DetectorBase::link,
        # emits RGBD rather than boxes, and accepts an omitted depth-only alias.
        # Source: src/Detector/w_YOLO26DepthEstONNX.cpp:link
        if entry['name'] == 'w_YOLO26DepthEstONNX':
            for field in ('parameters', 'dependencies'):
                entry[field] = [item for item in entry[field] if item['path'] != ['d_BBoxStreamOut']]
            for dependency in entry['dependencies']:
                if dependency['path'] == ['d_RGBFrameDepthOut']:
                    dependency.pop('required', None)
                    dependency['extraction'] = 'audited-adapter'
        dep_paths = {tuple(d['path']):d for d in entry['dependencies']}
        for parameter in entry['parameters']:
            dependency = dep_paths.get(tuple(parameter['path']))
            if dependency is not None:
                parameter['dependency'] = True
                parameter.pop('default',None)
                # Scalar instance lookups always consume a name string, even
                # when declaration inference cannot resolve the local variable.
                if not dependency['multiple'] and parameter['type'] != 'string':
                    parameter['type'] = 'string'
                    parameter['typeEvidence'] = 'instance-lookup'
                    parameter.pop('cppType',None)
                    parameter.pop('defaultExpression',None)
        for dep in entry['dependencies']:
            dep['containers'] = [c for c in entry['containers'] if dep['path'][:len(c['path'])] == c['path']]
    digest = hashlib.sha256()
    for path in paths:
        digest.update(str(path.relative_to(ROOT)).encode()+b'\0'+path.read_bytes()+b'\0')
    return {'schemaVersion':1,'title':'OpenKAI editor class catalog',
            'description':'Source-derived editor metadata; not a JSON Schema validator. See SCHEMA.md.',
            'generator':'tools/generate-schema.py','sourceDigest':digest.hexdigest(),
            'categories':sorted({c['category'] for c in catalog}), 'classes':catalog,
            'application':{'key':'APP','class':'InstanceMgr','parameters':[
                {'path':['class'],'type':'string','default':'InstanceMgr'},
                {'path':['bStdErr'],'type':'boolean','default':True,'source':'src/Instance/InstanceMgr.cpp:bStdErr'},
                {'path':['vInclude'],'type':'array','description':'Additional JSON paths resolved by OpenKAI at launch; the browser does not load them automatically.','source':'src/Instance/InstanceMgr.cpp:loadJsonFiles'}]},
            'audit':{'sourceFiles':len(paths),'classCount':len(catalog),'classDeclarations':sum(len(v) for v in variants.values()),'creatableClassCount':sum(c['creatable'] for c in catalog),'factoryClassesWithoutDeclaration':missing_registered,
                     'sourceFilesScanned':[str(p.relative_to(ROOT)) for p in paths],**dict(audit),
                     'diagnosticsCount':sum(len(c['diagnostics']) for c in records.values()),
                     'diagnostics':[dict(d,className=c['name']) for c in records.values() for d in c['diagnostics']],
                     'limitations':['Static extraction does not evaluate C++ preprocessing or validate a particular binary build.',
                                    'Ordinary extraction reads loadConfig/link; composed startup readers use explicit adapters. Runtime JSON commands are excluded.',
                                    'Only safely parsed literal/arithmetic defaults are emitted. Missing default means unknown, not required.',
                                    'Dynamic/composed readers use audited adapters; diagnostics identify unresolved readers. Keep unknown JSON fields when round-tripping.',
                                    'A wildcard path can denote an array item or object member; containers records the parent shape.']}}


def adapters(records, files, constants, symbol):
    def param(name,path,type_,source,**extra):
        records[name]['parameters'].append({'path':path,'type':type_,'source':source,'declaredIn':name,'extraction':'audited-adapter',**extra})
    def dep(name,path,target,source,multiple=False,target_kind='module'):
        records[name]['dependencies'].append({'path':path,'targetClass':target,'targetKind':target_kind,'multiple':multiple,'source':source,'declaredIn':name,'extraction':'audited-adapter'})
    param('InstanceMgr',['bStdErr'],'boolean','src/Instance/InstanceMgr.cpp:bStdErr',default=True)
    param('InstanceMgr',['vInclude'],'array','src/Instance/InstanceMgr.cpp:loadJsonFiles',description='Additional config paths loaded by the OpenKAI runtime.')
    # InstanceMgr's switch is not read by the individual class.
    param('Base',['bON'],'boolean','src/Instance/InstanceMgr.cpp:createAll',default=True,description='false disables this instance; true enables it.')
    param('d_DataObjBase',['type'],'string','src/Instance/InstanceMgr.cpp:createAll',default='dataObject',description='Create an independent DataObject rather than a worker module.')
    # A shared helper chooses keys at runtime and is called by both viewer classes.
    helper='src/UI/Viewer/SelectableOctGridSources.cpp:link'
    for name in ('w_WebGeometry','w_WebSelectableOctGrid','w_ImGuiSelectableOctGrid'):
        keys = ['vGeometry'] if name == 'w_WebGeometry' else ['vGeometry','vSelectableOctGrid']
        for key in keys:
            records[name]['containers'].append({'path':[key],'type':'array'})
            param(name,[key],'array',helper)
            targets = ['w_SelectableOctGridPCL'] if key == 'vSelectableOctGrid' else ['d_PCLFrame','d_LineFrame']
            for target in targets:
                input_key = target if key == 'vSelectableOctGrid' else target+'In'
                dep(name,[key,'*',input_key],target,helper,target_kind='module' if target=='w_SelectableOctGridPCL' else 'dataObject')
                param(name,[key,'*',input_key],'string',helper,dependency=True)
            if key == 'vGeometry':
                param(name,[key,'*','name'],'string',helper)
            for field,type_,default in [('bVisible','boolean',True),('matCol','array',[1,1,1,1]),('matLineWidth','number',1)]:
                param(name,[key,'*',field],type_,helper,default=default)
            fields=['nC'] if key == 'vSelectableOctGrid' else ['nP','nL','matPointSize']
            for field in fields:
                param(name,[key,'*',field],'number' if field=='matPointSize' else 'integer',helper,**({'default':2} if field=='matPointSize' else {}))
    # Grid input names are read in loadConfig and resolved from a member in link.
    dep('w_OctreeGridPCL',['d_PCLFrameVectorIn'],'d_PCLFrame','src/Universe/Grid/w_OctreeGridPCL.cpp:link',multiple=True,target_kind='dataObject')
    for parameter in records['w_OctreeGridPCL']['parameters']:
        if parameter['path'] == ['d_PCLFrameVectorIn']:
            parameter['dependency'] = True
            parameter['extraction'] = 'audited-adapter'
    # Native RoboSense drivers validate startup patches against constructor defaults.
    # DIFOP-only device fields are intentionally not launch configuration.
    for model in ('E1R','Airy'):
        path=f'src/Sensor/LiDAR/RoboSense/{model}/w_{model}.cpp'
        defaults=re.search(r'\bm_config\s*=\s*\{(.*?)\};', files[path], re.S)
        for match in re.finditer(r'\{\s*"([^"]+)",\s*(\{[^{}]*\}|"[^"]*"|true|false|[-\d.]+)\s*\}', defaults[1]):
            key,expression=match.groups()
            value=literal(expression,constants)
            if value is MISSING:
                raise ValueError(f'Unrecognized {model} default: '+key)
            kind='boolean' if isinstance(value,bool) else 'integer' if isinstance(value,int) else 'number' if isinstance(value,float) else 'array' if isinstance(value,list) else 'string'
            param('w_'+model,[key],kind,path+':loadConfig',default=value)
    # Livox startup accepts the keys returned by configValues(), including its
    # owned socket settings. Keep this list source-derived as controls evolve.
    for model in ('w_Livox1', 'w_Livox2'):
        lvx = records[model]
        method = next(m for m in lvx['_methods'] if m['name']=='configValues')
        for match in re.finditer(r'\{\s*"([^"]+)",\s*',method['body']):
            key = match[1]
            pair_end = closing(method['body'],match.start())
            expression = split_args(method['body'][match.start()+1:pair_end])[1]
            variable = re.search(r'\bm_\w+(?:\.m_\w+)*',expression)
            if not variable:
                raise ValueError('Unrecognized Livox configuration value: '+key)
            variable = variable[0]
            sym = symbol(lvx,variable,{})
            type_,evidence = infer_type(sym.get('cppType',''),variable,key)
            extra = {'cppVariable':variable,'cppType':sym.get('cppType',''),'typeEvidence':evidence}
            if expression.startswith('ipString('):
                type_ = 'string'
            elif expression.startswith('{'):
                type_ = 'array'
            elif sym.get('expr'):
                default_expression = sym['expr'] if expression==variable else expression.replace(variable,'('+sym['expr']+')')
                value = literal(default_expression,constants)
                if value is not MISSING:
                    extra['default'] = int(value) if type_=='integer' else value
            param(model,[key],type_,source_ref(method['file'],method['full'],method['offset']+match.start()),**extra)
    # Scepter startup consumes every key exposed by visitScControls, not jKv calls.
    sc_path='src/Vision/RGBD/w_Scepter.cpp'
    for match in re.finditer(r'\bvisitor\("([^\"]+)",\s*([^,]+),\s*"([^\"]+)"\)', files[sc_path]):
        key,variable,group=match.groups()
        expression=variable.replace('control.', 'm_scCtrl.')
        sym=symbol(records['w_Scepter'],expression,{})
        type_,_=infer_type(sym.get('cppType',''),expression,key)
        if any(x in key for x in ('ExposureTimes','AIModuleParams','InputFrames','PreviewFrames')):
            type_='array'
        elif type_=='json':
            if variable=='ntpIP': type_='string'
            elif variable.endswith('.enable'): type_='boolean'
            elif any(x in key for x in ('ExposureTimes','AIModuleParams','InputFrames','PreviewFrames')): type_='array'
            else: type_='integer'
        # Do not materialize SDK hardware overrides merely by adding a camera.
        param('w_Scepter',[key],type_,source_ref(sc_path,files[sc_path],match.start()),group=group)
    param('w_Scepter',['thread'],'object',sc_path+':loadConfig')
    param('w_Scepter',['pclStride'],'integer',sc_path+':controlSchema',default=1)
    # Orbbec contains an explicit catalog for optional hardware overrides.
    ob_path='src/Vision/RGBD/w_Orbbec.cpp'
    ob_text=files[ob_path]
    type_map={'bool':'boolean','int':'integer','float':'number'}
    for match in re.finditer(r'\{\{"key",\s*"([^\"]+)"\},\s*\{"type",\s*"([^\"]+)"\},\s*\{"category",\s*"([^\"]+)"\}', ob_text):
        key,type_,group=match.groups()
        param('w_Orbbec',[key],type_map.get(type_,type_),source_ref(ob_path,ob_text,match.start()),group=group,nullable=True)
    for method in records['w_Orbbec']['_methods']:
        if method['name']!='configValues': continue
        for match in re.finditer(r'\{"([^\"]+)",\s*(m_\w+)\}',method['body']):
            key,variable=match.groups()
            sym=symbol(records['w_Orbbec'],variable,{})
            type_,_=infer_type(sym.get('cppType',''),variable,key)
            param('w_Orbbec',[key],type_,ob_path+':configValues')
    # RealSense loadConfig passes configValues() through the validated startup
    # reader instead of calling the RGB/RGBD base readers. Extract its current
    # keys directly, including vector pairs and inherited member defaults.
    rs = records['w_RealSense']
    method = next(m for m in rs['_methods'] if m['name']=='configValues')
    for match in re.finditer(r'\{\s*"([^"]+)",\s*\{?(m_\w+)\b',method['body']):
        key,variable = match.groups()
        sym = symbol(rs,variable,{})
        type_,evidence = infer_type(sym.get('cppType',''),variable,key)
        extra = {'cppVariable':variable,'cppType':sym.get('cppType',''),'typeEvidence':evidence}
        expression = sym.get('expr')
        if key=='sensorOptions':
            type_='object'
            extra['description']='Optional SDK overrides grouped by sensor or filter. Omit an option or use null to keep its device value.'
        elif expression:
            value=literal(expression,constants)
            if value is not MISSING:
                extra['default']=value
            else:
                extra['defaultExpression']=expression
        param('w_RealSense',[key],type_,source_ref(method['file'],method['full'],method['offset']+match.start()),**extra)
    rs['containers'].append({'path':['sensorOptions'],'type':'object'})
    method = next(m for m in rs['_methods'] if m['name']=='applyConfig')
    domains = re.search(r'\bdomains\s*=\s*\{([^}]+)\}',method['body'])
    for domain in re.findall(r'"([^"]+)"',domains[1]):
        path=['sensorOptions',domain]
        source=source_ref(method['file'],method['full'],method['offset']+domains.start())
        rs['containers'].append({'path':path,'type':'object'})
        param('w_RealSense',path,'object',source,description='SDK option names (RS2_OPTION_*) for '+domain+'. Supported options depend on the connected device.')
        param('w_RealSense',path+['*'],'json',source,nullable=True,
              description='SDK option value: number, boolean, string, rectangle array, or null to retain the device value.')

    # GLIM accepts a nested patch over values loaded from configPath. Read the
    # field names and types from parameterDefaults, but do not inject fallback
    # literals: external config files and the selected plugins own the defaults.
    glim = records['w_GLIM']
    method = next(m for m in glim['_methods'] if m['name']=='parameterDefaults')
    source = method['file']+':loadConfig'
    param('w_GLIM',['parameters'],'object',source,description='Optional overrides of the GLIM configuration loaded from configPath.')
    glim['containers'].append({'path':['parameters'],'type':'object'})
    for key,type_ in (('bMapping','boolean'),('nMinPoints','integer')):
        param('w_GLIM',['parameters',key],type_,source,description='Overrides the top-level '+key+' setting.')
    groups = re.finditer(r'(?:\{"(preprocess)",\s*|result\["(\w+)"\]\s*=\s*)\{',method['body'])
    for group in groups:
        name=group[1] or group[2]
        path=['parameters',name]
        source=source_ref(method['file'],method['full'],method['offset']+group.start())
        description='Overrides values from the external GLIM configuration.'
        if name=='odometry':
            description+=' Available with the CT or CPU odometry plugin.'
        elif name in ('submap','global'):
            description+=' Available with the standard '+('sub_mapping' if name=='submap' else 'global_mapping')+' plugin.'
        param('w_GLIM',path,'object',source,description=description)
        glim['containers'].append({'path':path,'type':'object'})
        start=group.end()-1
        body=method['body'][start+1:closing(method['body'],start)]
        for field in re.finditer(r'\{"([^"]+)",\s*\w+\.param<(\w+)>',body):
            type_,_=infer_type(field[2],'',field[1])
            extra={}
            if field[1]=='keyframeStrategy':
                extra['description']='OVERLAP or DISPLACEMENT.'
            param('w_GLIM',path+[field[1]],type_,source_ref(method['file'],method['full'],method['offset']+start+1+field.start()),**extra)

    # Document nonlocal reads and dynamic helper reads without attributing them to callers.
    for name,record in records.items():
        for diagnostic in record['diagnostics']:
            if name=='SelectableOctGridSources':
                diagnostic['resolution']='Covered by the viewer adapters in this generator.'
            elif name=='w_OctreeGridPCL' and diagnostic.get('expression')=='name' and diagnostic.get('kind')=='unresolved-module-reference':
                diagnostic['resolution']='Covered by the d_PCLFrameVectorIn DataObject adapter; names are loaded before link.'
            elif name=='w_WebGeometry' and diagnostic.get('expression')=='*pConfig':
                diagnostic['resolution']='Reads bON from the referenced module, not this instance.'
    # The field below is read by UUID-specific helpers rather than jKv.
    param('w_OctreeGridPCL',['vSelectedCells'],'array','src/Universe/Grid/w_OctreeGridPCL.cpp:loadConfig',description='Selected cell UUID strings; each ID must refer to the configured grid.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true',help='Fail if checked-in catalog/mirror differs from regenerated output.')
    parser.add_argument('--overrides',type=Path,help='Optional JSON overrides: {classes:{Class:{parameters:[],dependencies:[],...}}}; path entries replace generated entries.')
    args = parser.parse_args()
    schema = generate()
    if args.overrides:
        overrides=json.loads(args.overrides.read_text())
        by_name={c['name']:c for c in schema['classes']}
        for name,change in overrides.get('classes',{}).items():
            if name not in by_name:
                raise ValueError('Unknown class in overrides: '+name)
            for field,value in change.items():
                if field in ('parameters','dependencies','containers'):
                    combined={tuple(item['path']):item for item in by_name[name][field]}
                    for item in value:
                        combined[tuple(item['path'])]=item
                    by_name[name][field]=list(combined.values())
                else:
                    by_name[name][field]=value
        schema['overrides']=str(args.overrides)
    pretty=json.dumps(schema,indent=2,ensure_ascii=False)+'\n'
    compact=json.dumps(schema,separators=(',',':'),ensure_ascii=False)
    mirror='// Generated by tools/generate-schema.py; edit the source or use --overrides.\nwindow.OPENKAI_SCHEMA = '+compact+';\n'
    outputs={OUT/'OpenKAI.json':pretty,OUT/'js/schema-data.js':mirror}
    if args.check:
        stale=[str(p.relative_to(ROOT)) for p,text in outputs.items() if not p.exists() or p.read_text()!=text]
        if stale:
            raise SystemExit('Schema is stale: '+', '.join(stale))
    else:
        for path,text in outputs.items():
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_text(text)
    print(json.dumps({k:v for k,v in schema['audit'].items() if k not in ('sourceFilesScanned','limitations','diagnostics')},indent=2))


if __name__=='__main__':
    main()
