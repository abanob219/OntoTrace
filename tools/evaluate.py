#!/usr/bin/env python3
"""Independent exact synthetic expectations; no network or external packages."""
import argparse
import json
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]

def run(binary, fixture, mode, *args):
    return subprocess.check_output([
        str(binary), mode, *(str(fixture / file) for file in
        ('schema.tsv', 'entities.tsv', 'claims.tsv')), *args
    ], text=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default=ROOT / 'build' / 'ontotrace', type=Path)
    parser.add_argument('--fixture', default=ROOT / 'fixtures', type=Path)
    parser.add_argument('--iterations', default=30, type=int, choices=range(1, 1001), metavar='[1-1000]')
    args = parser.parse_args()
    binary = args.binary.resolve()
    data = json.loads(run(binary, args.fixture, 'json'))
    expected_edges = {
        ('r1', 'leads', 'p1'): (False, 2),
        ('p1', 'hosted_by', 'l1'): (False, 1),
        ('l1', 'located_in', 'c1'): (False, 1),
        ('r2', 'leads', 'p2'): (False, 1),
        ('p2', 'hosted_by', 'l2'): (False, 1),
        ('l2', 'located_in', 'c2'): (False, 1),
        ('r1', 'member_of', 'l1'): (True, 1),
        ('r1', 'member_of', 'l2'): (True, 1),
        ('r1', 'collaborates_with', 'r2'): (False, 1)
    }
    expected_status = [
        'accepted','duplicate','accepted','accepted','accepted','accepted',
        'accepted','accepted','accepted','accepted','rejected','rejected',
        'rejected','rejected','rejected','rejected','rejected','accepted'
    ]
    expected_rejections = [
        'subject_ambiguous_alias','object_unknown_alias','type_mismatch',
        'unknown_relation','invalid_confidence','inconsistent_evidence_confidence',
        'malformed_record'
    ]
    observed_edges = {(e['subject'], e['relation'], e['object']):
                      (e['conflict'], len(e['evidence'])) for e in data['edges']}
    observed_status = [d['status'] for d in data['decisions']]
    observed_rejections = [d['reason'] for d in data['decisions'] if d['status'] == 'rejected']
    truth_keys, pred_keys = set(expected_edges), set(observed_edges)
    tp = len(truth_keys & pred_keys)
    precision, recall = tp / len(pred_keys), tp / len(truth_keys)
    assert observed_edges == expected_edges, observed_edges
    assert observed_status == expected_status, observed_status
    assert observed_rejections == expected_rejections, observed_rejections
    trusted = json.loads(run(binary, args.fixture, 'path', 'MV', 'Lumen', '80'))
    assert trusted['found'] and [s['relation'] for s in trusted['steps']] == ['leads','hosted_by','located_in']
    blocked = json.loads(run(binary, args.fixture, 'path', 'MV', 'Sunfield', '80'))
    assert not blocked['found']
    diagnostic = json.loads(run(binary, args.fixture, 'path', 'MV', 'Sunfield', '70', '--include-conflicts'))
    assert diagnostic['found'] and len(diagnostic['steps']) == 1
    baseline = run(binary, args.fixture, 'json')
    start = time.perf_counter()
    for _ in range(args.iterations):
        assert run(binary, args.fixture, 'json') == baseline
    elapsed = time.perf_counter() - start
    print(json.dumps({
        'fixture': 'synthetic-fictional-v1',
        'records': len(expected_status), 'accepted': observed_status.count('accepted'),
        'duplicates': observed_status.count('duplicate'), 'rejected': observed_status.count('rejected'),
        'edges': len(observed_edges), 'conflicted_edges': sum(v[0] for v in observed_edges.values()),
        'edge_precision': precision, 'edge_recall': recall,
        'exact_status_sequence': True, 'exact_rejection_sequence': True,
        'trusted_path_hops': len(trusted['steps']), 'diagnostic_path_checked': True,
        'conflict_and_threshold_filtered_path_checked': True,
        'deterministic_byte_identical_runs': args.iterations,
        'mean_process_and_graph_ms': round(1000 * elapsed / args.iterations, 3)
    }, indent=2))
if __name__ == '__main__':
    main()
