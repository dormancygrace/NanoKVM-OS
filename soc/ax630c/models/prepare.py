"""Prepare fixed-shape PP-OCR recognizers for Pulsar2 on the AX620E family."""
import contextlib
import io
import json
from pathlib import Path
import random
import tarfile

import numpy as np
import onnx
import onnxruntime as ort
from PIL import Image, ImageDraw, ImageFont
import yaml


def calibrate(width=320):
    rng = random.Random(630)
    words = ('данные файл загрузка отправить диски клавиатура шрифт доступ проверка пароль запуск сервер '
             'состояние питание вход выход версия система отменить подтвердить сохранение сеть выключение '
             'управление устройство ошибки журнал память команды меню далее открыть назад удалить выполнить '
             'строка ожидание копировать Debian Linux BIOS root 0123456789 /etc/init.d').split()
    with tarfile.open('cyr.tar.gz', 'w:gz') as archive:
        for i in range(64):
            bg, fg = rng.randrange(40), rng.randrange(200, 256)
            if i % 2:
                bg, fg = fg, bg
            image = Image.new('RGB', (width, 48), (bg,) * 3)
            face = 'DejaVuSans' + rng.choice(['', 'Mono', '-Bold', 'Mono-Bold']) + '.ttf'
            font = ImageFont.truetype(face, rng.randint(21, 36))
            ImageDraw.Draw(image).text((1, 23), ' '.join(rng.choices(words, k=3)),
                                       font=font, anchor='lm', fill=(fg,) * 3)
            data = io.BytesIO()
            image.save(data, 'PNG')
            info = tarfile.TarInfo(f'{i:03}.png')
            info.size = data.tell()
            data.seek(0)
            archive.addfile(info, data)


def session(model, optimize=False):
    options = ort.SessionOptions()
    options.intra_op_num_threads = 2
    if optimize:
        options.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_BASIC
        options.optimized_model_filepath = 'static.onnx'
    return ort.InferenceSession(model.SerializeToString(), options)


def recognizer(name, scale, bias, minimum, width=320):
    model = onnx.load(name + '.onnx')
    reference = session(model)
    model.ir_version = 8
    for dim, size in zip(model.graph.input[0].type.tensor_type.shape.dim, [1, 3, 48, width]):
        dim.dim_value = size
    del model.graph.value_info[:]
    session(model, optimize=True)
    model = onnx.load('static.onnx')
    graph = model.graph
    # The v5 export uses opset 7. Slice takes tensor inputs from opset 10.
    if name == 'cyr':
        for node in graph.node:
            if node.op_type != 'Slice':
                continue
            attrs = {a.name: list(a.ints) for a in node.attribute}
            for key in ('starts', 'ends', 'axes'):
                tensor = node.name + '_' + key
                graph.initializer.append(onnx.numpy_helper.from_array(np.array(attrs[key], dtype=np.int64), tensor))
                node.input.append(tensor)
            del node.attribute[:]
        for op in model.opset_import:
            if not op.domain:
                op.version = 11
    params = {p.name: p for p in graph.initializer}
    for node in graph.node:
        if node.name in (scale, bias):
            # Keep the first normalization's channel axis explicit across a transpose.
            p = params[node.input[1]]
            tensor = p.name + '_full'
            graph.initializer.append(onnx.numpy_helper.from_array(onnx.numpy_helper.to_array(p).reshape(1, 1, -1), tensor))
            node.input[1] = tensor
        if node.op_type == 'Conv':
            # Near-zero kernels make the integer bias overflow in the AX620E backend.
            p = params[node.input[1]]
            weights = onnx.numpy_helper.to_array(p).copy()
            peaks = np.max(np.abs(weights).reshape(len(weights), -1), axis=1)
            weights[peaks < minimum, 0, 0, 0] = minimum
            p.CopyFrom(onnx.numpy_helper.from_array(weights, p.name))
    onnx.checker.check_model(model)
    converted = session(model)
    with tarfile.open('cyr.tar.gz') as samples:
        for entry in samples:
            with Image.open(samples.extractfile(entry)) as image:
                x = np.asarray(image, dtype=np.float32).transpose(2, 0, 1)[None]
            feed = {'x': (x - 127.5) / 127.5}
            expected = reference.run(None, feed)[0]
            actual = converted.run(None, feed)[0]
            np.testing.assert_array_equal(actual.argmax(-1), expected.argmax(-1))
    onnx.save(model, name + '-static.onnx')


def config(name):
    screen = name == 'screen'
    filename = 'screen.onnx' if screen else name + '-static.onnx'
    values = {
        'input': filename, 'output_dir': 'out-' + name, 'output_name': name + '.axmodel',
        'model_type': 'ONNX', 'target_hardware': 'AX620E', 'npu_mode': 'NPU2',
        'quant': {
            'input_configs': [{
                'tensor_name': 'DEFAULT', 'calibration_dataset': 'screen.tar.gz' if screen else 'cyr.tar.gz',
                'calibration_format': 'Image', 'calibration_size': -1,
                'calibration_mean': [0 if screen else 127.5] * 3,
                'calibration_std': [255 if screen else 127.5] * 3,
            }],
            'calibration_method': 'MinMax', 'conv_bias_data_type': 'FP32',
            'layer_configs': [{'start_tensor_names': ['DEFAULT'], 'end_tensor_names': ['DEFAULT'],
                               'data_type': 'U16' if screen else 'U8'}],
        },
        'input_processors': [{
            'tensor_name': 'DEFAULT', 'tensor_format': 'BGR', 'tensor_layout': 'NCHW',
            'src_format': 'BGR', 'src_dtype': 'FP32', 'src_layout': 'NCHW', 'csc_mode': 'NoCSC',
        }],
        'compiler': {'check': 2},
    }
    Path(name + '.json').write_text(json.dumps(values, indent=2))


def dictionary(name):
    return yaml.safe_load(Path(name + '.yml').read_text(encoding='utf-8'))['PostProcess']['character_dict']


def screens():
    import synth

    # The training generator uses optional CJK fonts absent in the compiler image.
    synth.CJK = synth.SANS
    with tarfile.open('screen.tar.gz', 'w:gz') as archive:
        for i in range(80):
            random.seed(10500 + i)
            label = synth.CLASSES[i % len(synth.CLASSES)]
            w, h = random.choice(synth.RESOLUTIONS)
            image = Image.new('RGB', (w // 2, h // 2))
            synth.DRAW[label](image, ImageDraw.Draw(image), *image.size)
            data = io.BytesIO()
            image.resize(synth.INPUT, Image.Resampling.BILINEAR).save(data, 'PNG')
            info = tarfile.TarInfo(f'{i:03}.png')
            info.size = data.tell()
            data.seek(0)
            archive.addfile(info, data)


if __name__ == '__main__':
    keys = dictionary('cyr')
    if len(keys) != 850 or any(not key or '\n' in key or '\r' in key for key in keys):
        raise ValueError('unexpected Cyrillic dictionary')
    Path('cyr.txt').write_text('\n'.join(keys) + '\n', encoding='utf-8')
    if not dictionary('sure') == dictionary('small') == dictionary('axera'):
        raise ValueError('different alphabets for first and second recognition')
    # Keep the CTC blank and final space when mapping the SG2002 Latin
    # alphabet back to the output columns of the full 320-wide models.
    latin = Path('latin.txt').read_text(encoding='utf-8').splitlines()
    full = dictionary('small')
    indices = [0] + [full.index(c) + 1 for c in latin] + [len(full) + 1]
    if len(indices) != 522 or indices != sorted(set(indices)):
        raise ValueError('unexpected Latin alphabet')
    np.asarray(indices, dtype='<u2').tofile('latin.map')
    for width in (160, 640):
        folder = Path(str(width))
        folder.mkdir()
        for name in ('cyr.onnx', 'latin.onnx'):
            (folder / name).hardlink_to(name)
        with contextlib.chdir(folder):
            calibrate(width)
            recognizer('cyr', 'Mul.146', 'Add.180', 0.005, width)
            recognizer('latin', 'Mul.52', 'Add.160', 0.0002, width)
            config('cyr')
            config('latin')
    calibrate()
    recognizer('cyr', 'Mul.146', 'Add.180', 0.005)
    recognizer('sure', 'Mul.57', 'Add.172', 0.0002)
    config('cyr')
    config('sure')
    screens()
    config('screen')
