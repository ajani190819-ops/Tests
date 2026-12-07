#!/usr/bin/env python3
"""Reproducible offline distillation of Alive's tiny local animation policy.

No owner/device data. An authored synthetic teacher defines animation tastes,
not recognition or real emotions. --train regenerates the small JSON and the
embedded C# weights; --check validates shipped weights without training/writing.
NumPy is build/test tooling only. Runtime uses 223 constants and scalar C#5.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MODEL = ROOT / 'keyboard-lighting/alive-policy.json'
ENGINE = ROOT / 'keyboard-lighting/Aura-Background.ps1'
INPUTS = ['activity', 'load', 'sound', 'motion_a', 'motion_b', 'motion_c', 'motion_d',
          'low_battery', 'curiosity', 'goal_distance']
OUTPUTS = ['rest', 'explore', 'attend', 'listen', 'aim', 'split', 'pace']
SEED = 190819
BEGIN = '  // BEGIN GENERATED ALIVE POLICY\n'
END = '  // END GENERATED ALIVE POLICY\n'


def numpy():
    os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')
    import numpy as np
    return np


def samples(seed, count):
    np = numpy()
    rng = np.random.default_rng(seed)
    x = rng.random((count, 10))
    x[:, :7] *= rng.random((count, 7)) > 0.60
    # A missing Computer source removes BOTH context features; optional camera
    # regions disappear together. Distinct masks cover missing physical sources.
    x[:, :2] *= (rng.random(count) > 0.30)[:, None]
    x[:, 3:7] *= (rng.random(count) > 0.45)[:, None]
    x[:, 7] = (rng.random(count) > 0.85).astype(float)
    return x


def teacher(x):
    """Explicit design labels; a synthetic animation policy, not observed truth."""
    np = numpy()
    activity, load, sound = x[:, 0], x[:, 1], x[:, 2]
    motion = np.max(x[:, 3:7], axis=1)
    low, curiosity, distance = x[:, 7], x[:, 8], x[:, 9]
    rest = 2.0 - 1.8*curiosity - 3.2*activity - 1.8*load - 3.5*sound - 3.2*motion - distance + 0.3*low
    explore = 2.8*curiosity + 2.0*distance + 1.4*activity - 1.3*load - 2.0*sound - 1.8*motion - 0.5*low
    attend = -0.5 + 3.8*load + 4.6*motion + 0.5*activity - 2.0*sound
    listen = -0.4 + 5.8*sound + 0.2*activity
    aim = (0.25 + x[:, 3:7] @ np.array([0.05, 0.35, 0.65, 0.95])) / (0.5 + np.sum(x[:, 3:7], axis=1))
    split = np.clip(0.18 + 0.40*curiosity + 0.22*sound + 0.18*activity - 0.10*load, 0.05, 0.95)
    pace = np.clip(0.20 + 0.35*activity + 0.25*sound + 0.10*motion + 0.20*curiosity - 0.15*low, 0.05, 0.95)
    actions = np.column_stack([aim, split, pace])
    return np.column_stack([rest, explore, attend, listen, np.log(actions/(1-actions))])


def predict(weights, x):
    np = numpy()
    w = np.asarray(weights, dtype=float)
    first, second = w[:132].reshape(12, 11), w[132:].reshape(7, 13)
    hidden = np.tanh(x @ first[:, :10].T + first[:, 10])
    result = hidden @ second[:, :12].T + second[:, 12]
    result[:, 4:] = 1/(1+np.exp(-np.clip(result[:, 4:], -40, 40)))
    return result


def metrics(weights):
    np = numpy()
    x = samples(SEED + 1, 4096)
    expected = teacher(x)
    actual = predict(weights, x)
    expected_actions = 1/(1+np.exp(-expected[:, 4:]))
    return {'heldout_samples': len(x),
            'state_agreement': float(np.mean(np.argmax(actual[:, :4], axis=1) == np.argmax(expected[:, :4], axis=1))),
            'action_mae': float(np.mean(np.abs(actual[:, 4:]-expected_actions)))}


def block(weights):
    values = ',\n'.join('    ' + ', '.join(format(v, '.10g') for v in weights[i:i+8])
                         for i in range(0, len(weights), 8))
    return BEGIN + '  static readonly double[] Weights = new double[] {\n' + values + '\n  };\n' + END


def train():
    np = numpy()
    rng = np.random.default_rng(SEED)
    x = samples(SEED, 6144)
    y = teacher(x)
    w1 = rng.normal(0, 0.22, (10, 12)); b1 = np.zeros(12)
    w2 = rng.normal(0, 0.22, (12, 7)); b2 = np.zeros(7)
    parameters = [w1, b1, w2, b2]
    first = [np.zeros_like(p) for p in parameters]
    second = [np.zeros_like(p) for p in parameters]
    for epoch in range(1, 2401):
        hidden = np.tanh(x @ w1 + b1)
        error = (hidden @ w2 + b2 - y) * (2/(len(x)*7))
        back = (error @ w2.T) * (1-hidden*hidden)
        gradients = [x.T @ back, np.sum(back, axis=0), hidden.T @ error, np.sum(error, axis=0)]
        for i, (p, g) in enumerate(zip(parameters, gradients)):
            first[i] = 0.9*first[i] + 0.1*g
            second[i] = 0.999*second[i] + 0.001*g*g
            p -= 0.012 * (first[i]/(1-0.9**epoch)) / (np.sqrt(second[i]/(1-0.999**epoch))+1e-8)
    weights = np.concatenate([np.column_stack([w1.T, b1]).ravel(), np.column_stack([w2.T, b2]).ravel()])
    return [float(format(v, '.10g')) for v in weights]


def validate(model):
    np = numpy()
    assert model['schema'] == 1 and model['shape'] == [10, 12, 7]
    assert model['inputs'] == INPUTS and model['outputs'] == OUTPUTS
    assert model['seed'] == SEED and model['training_samples'] == 6144 and model['epochs'] == 2400
    assert model['provenance'] == 'offline synthetic authored-policy distillation; no owner/device recordings'
    w = model['weights']
    assert len(w) == 223 and np.all(np.isfinite(w))
    assert model['weights_sha256'] == hashlib.sha256(json.dumps(w, separators=(',', ':')).encode()).hexdigest()
    m = metrics(w)
    assert m['state_agreement'] > 0.96, m
    assert m['action_mae'] < 0.025, m
    for name, value in m.items():
        assert abs(model['validation'][name] - value) < 1e-10, 'recorded validation drift: ' + name
    source = ENGINE.read_text(encoding='ascii')
    assert source.count(BEGIN) == source.count(END) == 1
    assert source[source.index(BEGIN):source.index(END)+len(END)] == block(w), 'embedded policy differs from model'
    return m


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--train', action='store_true')
    mode.add_argument('--check', action='store_true')
    args = parser.parse_args(argv)
    if args.train:
        weights = train()
        model = {'schema': 1, 'shape': [10, 12, 7], 'inputs': INPUTS, 'outputs': OUTPUTS,
                 'provenance': 'offline synthetic authored-policy distillation; no owner/device recordings',
                 'seed': SEED, 'training_samples': 6144, 'epochs': 2400,
                 'weights_sha256': hashlib.sha256(json.dumps(weights, separators=(',', ':')).encode()).hexdigest(),
                 'weights': weights, 'validation': metrics(weights)}
        source = ENGINE.read_text(encoding='ascii')
        start = source.index(BEGIN); end = source.index(END)+len(END)
        ENGINE.write_text(source[:start]+block(weights)+source[end:], encoding='ascii')
        MODEL.write_text(json.dumps(model, indent=2)+'\n', encoding='ascii')
    print('Alive policy valid:', json.dumps(validate(json.loads(MODEL.read_text(encoding='ascii'))), sort_keys=True))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
