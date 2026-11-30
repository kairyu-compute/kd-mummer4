#!/usr/bin/env python3
"""Differential parity test suite for kd-mummer4 (BeagleMUM) vs stock MUMmer 4.0.1."""

from __future__ import annotations

import argparse
import random
import subprocess
import sys
import tempfile
from pathlib import Path


def revcomp(seq: str) -> str:
    return seq.translate(str.maketrans("ACGTacgt", "TGCAtgca"))[::-1]


def mutate_snps(seq: str, rng: random.Random, rate: float = 0.008) -> str:
    bases = "ACGT"
    out = list(seq)
    for i in range(len(out)):
        if rng.random() < rate:
            out[i] = rng.choice([b for b in bases if b != out[i]])
    return "".join(out)


def generate_synthetic_genomes(tmp: Path) -> tuple[Path, Path]:
    rng = random.Random(20260402)
    bases = "ACGT"
    chr1 = "".join(rng.choice(bases) for _ in range(80000))
    chr2 = "".join(rng.choice(bases) for _ in range(60000))

    # Planted inversion on chr1 [25000:40000], deletion [55000:56200], insertion at 65000
    ins = "".join(rng.choice(bases) for _ in range(900))
    q_chr1 = (
        mutate_snps(chr1[:25000], rng, 0.006)
        + revcomp(mutate_snps(chr1[25000:40000], rng, 0.006))
        + mutate_snps(chr1[40000:55000], rng, 0.006)
        + mutate_snps(chr1[56200:65000], rng, 0.006)
        + ins
        + mutate_snps(chr1[65000:], rng, 0.006)
    )
    # Planted translocation of 12 kb segment on chr2
    q_chr2 = (
        mutate_snps(chr2[:15000], rng, 0.007)
        + mutate_snps(chr2[27000:45000], rng, 0.007)
        + mutate_snps(chr2[15000:27000], rng, 0.007)
        + mutate_snps(chr2[45000:], rng, 0.007)
    )

    ref_fa = tmp / "syn_ref.fa"
    qry_fa = tmp / "syn_qry.fa"
    ref_fa.write_text(f">chr1\n{chr1}\n>chr2\n{chr2}\n", encoding="utf-8")
    qry_fa.write_text(f">chr1\n{q_chr1}\n>chr2\n{q_chr2}\n", encoding="utf-8")
    return ref_fa, qry_fa


def canonicalize_delta(text: str) -> tuple[str, list[str]]:
    """Split delta file into header (excluding path line) and sorted per-pair blocks."""
    lines = text.splitlines()
    assert len(lines) >= 2 and lines[1] == "NUCMER", f"Invalid delta header: {lines[:3]}"
    header = lines[1]
    blocks: list[str] = []
    cur: list[str] = []
    for line in lines[2:]:
        if line.startswith(">"):
            if cur:
                blocks.append("\n".join(cur))
            cur = [line]
        else:
            cur.append(line)
    if cur:
        blocks.append("\n".join(cur))
    blocks.sort()
    return header, blocks


def run_cmd(cmd: list[str], cwd: Path | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)


def verify_nucmer_pipeline(
    label: str,
    stock_bin_dir: Path,
    kd_bin_dir: Path,
    ref_fa: Path,
    qry_fa: Path,
    tmp: Path,
    threads: int,
    kd_extra_args: list[str] | None = None,
    exact_delta_order: bool = False,
) -> int:
    sub = tmp / label
    sub.mkdir(parents=True, exist_ok=True)
    s_pref = sub / "stock"
    k_pref = sub / "kd"

    p_s = run_cmd([str(stock_bin_dir / "nucmer"), "-t", str(threads), "-p", str(s_pref), str(ref_fa), str(qry_fa)])
    assert p_s.returncode == 0, f"[{label}] stock nucmer failed: {p_s.stderr.decode('utf-8', 'replace')}"

    kd_cmd = [str(kd_bin_dir / "kd-nucmer")]
    if kd_extra_args:
        kd_cmd.extend(kd_extra_args)
    else:
        kd_cmd.extend(["-t", str(threads)])
    kd_cmd.extend(["-p", str(k_pref), str(ref_fa), str(qry_fa)])
    p_k = run_cmd(kd_cmd)
    assert p_k.returncode == 0, f"[{label}] kd-nucmer failed: {p_k.stderr.decode('utf-8', 'replace')}"

    s_delta = Path(f"{s_pref}.delta").read_text(encoding="utf-8")
    k_delta = Path(f"{k_pref}.delta").read_text(encoding="utf-8")
    if exact_delta_order:
        assert s_delta == k_delta, f"[{label}] exact delta mismatch!"
    else:
        assert canonicalize_delta(s_delta) == canonicalize_delta(k_delta), f"[{label}] canonical delta mismatch!"
    print(f"PASS  {label + '_nucmer_delta':46s}  ({len(k_delta.splitlines())} lines, 0 diffs)")

    # delta-filter -1 and -m
    checks = 1
    for flt_flag, flt_tag in [("-1", "1delta"), ("-m", "mdelta")]:
        p_sf = run_cmd([str(stock_bin_dir / "delta-filter"), flt_flag, f"{s_pref}.delta"])
        p_kf = run_cmd([str(kd_bin_dir / "kd-delta-filter"), flt_flag, f"{k_pref}.delta"])
        assert p_sf.returncode == 0 and p_kf.returncode == 0
        sf_path = sub / f"stock.{flt_tag}"
        kf_path = sub / f"kd.{flt_tag}"
        sf_path.write_bytes(p_sf.stdout)
        kf_path.write_bytes(p_kf.stdout)
        assert canonicalize_delta(p_sf.stdout.decode()) == canonicalize_delta(p_kf.stdout.decode()), (
            f"[{label}] delta-filter {flt_flag} mismatch"
        )
        print(f"PASS  {label + '_delta_filter_' + flt_tag:46s}  ({p_kf.stdout.count(b'\n')} lines, 0 diffs)")
        checks += 1

    # show-coords -rclTH (reference-sorted, deterministic across thread counts)
    p_sc = run_cmd([str(stock_bin_dir / "show-coords"), "-rclTH", str(sub / "stock.1delta")])
    p_kc = run_cmd([str(kd_bin_dir / "kd-show-coords"), "-rclTH", str(sub / "kd.1delta")])
    assert p_sc.returncode == 0 and p_kc.returncode == 0
    assert p_sc.stdout == p_kc.stdout and len(p_kc.stdout) > 0, f"[{label}] show-coords -rclTH mismatch"
    print(f"PASS  {label + '_show_coords':46s}  ({p_kc.stdout.count(b'\n')} records, 0 diffs)")
    checks += 1

    # show-snps -ClrT
    p_ss = run_cmd([str(stock_bin_dir / "show-snps"), "-ClrT", str(sub / "stock.1delta")])
    p_ks = run_cmd([str(kd_bin_dir / "kd-show-snps"), "-ClrT", str(sub / "kd.1delta")])
    assert p_ss.returncode == 0 and p_ks.returncode == 0
    assert p_ss.stdout == p_ks.stdout and len(p_ks.stdout) > 0, f"[{label}] show-snps mismatch"
    print(f"PASS  {label + '_show_snps':46s}  ({p_ks.stdout.count(b'\n')} records, 0 diffs)")
    checks += 1

    return checks


def main() -> int:
    parser = argparse.ArgumentParser(description="Differential parity suite for kd-mummer4 vs stock MUMmer 4.0.1")
    parser.add_argument("--stock-bin", type=Path, required=True, help="Directory containing stock mummer4 binaries")
    parser.add_argument("--kd-bin", type=Path, required=True, help="Directory containing kd-mummer4 and kd-* entrypoints")
    parser.add_argument("--annot-dir", type=Path, default=None, help="Optional Canidae annotation_data directory")
    args = parser.parse_args()
    stock_bin = args.stock_bin.resolve()
    kd_bin = args.kd_bin.resolve()

    checks = 0

    # 1. CLI diagnostics and validation
    p_ver = run_cmd([str(kd_bin / "kd-mummer4"), "--version"])
    assert p_ver.returncode == 0 and b"kd-mummer4 0.1.0rc1" in p_ver.stdout
    print(f"PASS  {'version_string':46s}  ({p_ver.stdout.decode().strip()})")
    checks += 1

    p_doc = run_cmd([str(kd_bin / "kd-mummer4"), "--doctor"])
    assert p_doc.returncode == 0 and b"codename: BeagleMUM" in p_doc.stdout and b"libexec_tools_ok: yes" in p_doc.stdout
    print(f"PASS  {'doctor_diagnostics':46s}  (rc=0)")
    checks += 1

    p_doc2 = run_cmd([str(kd_bin / "kd-nucmer"), "--doctor"])
    assert p_doc2.returncode == 0 and b"codename: BeagleMUM" in p_doc2.stdout
    print(f"PASS  {'kd_nucmer_doctor':46s}  (rc=0)")
    checks += 1

    p_bad = run_cmd([str(kd_bin / "kd-nucmer"), "--memory-budget", "bogus", "a.fa", "b.fa"])
    assert p_bad.returncode == 1 and b"invalid --memory-budget" in p_bad.stderr
    print(f"PASS  {'invalid_memory_budget_rejected':46s}  (rc=1)")
    checks += 1

    with tempfile.TemporaryDirectory(prefix="kd_m4_parity_") as td:
        tmp = Path(td)
        syn_ref, syn_qry = generate_synthetic_genomes(tmp)

        # 2. Synthetic genomes: exact single-thread parity
        checks += verify_nucmer_pipeline("syn_t1", stock_bin, kd_bin, syn_ref, syn_qry, tmp, threads=1, exact_delta_order=True)

        # 3. Synthetic genomes: multi-thread parity (-t 4)
        checks += verify_nucmer_pipeline("syn_t4", stock_bin, kd_bin, syn_ref, syn_qry, tmp, threads=4, exact_delta_order=False)

        # 4. Synthetic genomes: --memory-budget 256M (verifies auto --batch and -t injection + 0 diffs)
        sub_b = tmp / "syn_budget"
        sub_b.mkdir()
        p_b = run_cmd([str(kd_bin / "kd-nucmer"), "--memory-budget", "256M", "-p", str(sub_b / "b"), str(syn_ref), str(syn_qry)])
        assert p_b.returncode == 0
        berr = p_b.stderr.decode("utf-8", "replace")
        assert "[M::kd_mummer4_budget]" in berr and "--batch " in berr and "-t 1" in berr, f"Unexpected budget log: {berr}"
        p_bf = run_cmd([str(kd_bin / "kd-delta-filter"), "-1", str(sub_b / "b.delta")])
        assert p_bf.returncode == 0
        (sub_b / "b.1delta").write_bytes(p_bf.stdout)
        p_bc = run_cmd([str(kd_bin / "kd-show-coords"), "-rclTH", str(sub_b / "b.1delta")])
        p_sc_ref = run_cmd([str(stock_bin / "show-coords"), "-rclTH", str(tmp / "syn_t1" / "stock.1delta")])
        assert p_bc.returncode == 0 and p_bc.stdout == p_sc_ref.stdout
        print(f"PASS  {'syn_memory_budget_256M_coords':46s}  ({p_bc.stdout.count(b'\n')} records, 0 diffs)")
        checks += 1

        # 5. User override preservation under --memory-budget
        p_ovr = run_cmd([
            str(kd_bin / "kd-nucmer"), "--memory-budget", "256M", "--batch", "5000000", "-t", "2",
            "-p", str(sub_b / "ovr"), str(syn_ref), str(syn_qry),
        ])
        assert p_ovr.returncode == 0
        oerr = p_ovr.stderr.decode("utf-8", "replace")
        assert "--batch (user)" in oerr and "-t (user)" in oerr, f"User override not respected: {oerr}"
        print(f"PASS  {'memory_budget_user_override_log':46s}  (verified)")
        checks += 1

        # 6. Direct mummer parity (-mum -b -c -l 20)
        p_sm = run_cmd([str(stock_bin / "mummer"), "-mum", "-b", "-c", "-l", "20", "-qthreads", "1", str(syn_ref), str(syn_qry)])
        p_km = run_cmd([str(kd_bin / "kd-mummer"), "-mum", "-b", "-c", "-l", "20", "-qthreads", "1", str(syn_ref), str(syn_qry)])
        assert p_sm.returncode == 0 and p_km.returncode == 0 and p_sm.stdout == p_km.stdout and len(p_km.stdout) > 0
        print(f"PASS  {'syn_mummer_mum_t1':46s}  ({p_km.stdout.count(b'\n')} lines, 0 diffs)")
        checks += 1

        # 7. dnadiff parity (.1coords and .snps byte-exact; .report sorted lines to account for Perl hash order)
        dd_s = tmp / "dd_stock"
        dd_k = tmp / "dd_kd"
        dd_s.mkdir()
        dd_k.mkdir()
        p_dds = run_cmd([str(stock_bin / "dnadiff"), "-p", "out", str(syn_ref), str(syn_qry)], cwd=dd_s)
        p_ddk = run_cmd([str(kd_bin / "kd-dnadiff"), "-p", "out", str(syn_ref), str(syn_qry)], cwd=dd_k)
        assert p_dds.returncode == 0, f"stock dnadiff failed: {p_dds.stderr.decode()}"
        assert p_ddk.returncode == 0, f"kd-dnadiff failed: {p_ddk.stderr.decode()}"
        assert (dd_s / "out.1coords").read_bytes() == (dd_k / "out.1coords").read_bytes()
        assert (dd_s / "out.snps").read_bytes() == (dd_k / "out.snps").read_bytes()
        assert sorted((dd_s / "out.report").read_text().splitlines()) == sorted((dd_k / "out.report").read_text().splitlines())
        print(f"PASS  {'syn_dnadiff_report_1coords_snps':46s}  (0 diffs)")
        checks += 1

        # 8. promer smoke check (verifies upstream @BIN_DIR fix works end-to-end!)
        pr_dir = tmp / "promer_test"
        pr_dir.mkdir()
        p_pr = run_cmd([str(kd_bin / "kd-promer"), "-p", "pro", str(syn_ref), str(syn_qry)], cwd=pr_dir)
        assert p_pr.returncode == 0 and (pr_dir / "pro.delta").is_file(), f"kd-promer failed: {p_pr.stderr.decode()}"
        print(f"PASS  {'syn_promer_upstream_bugfix_works':46s}  (delta ok)")
        checks += 1

        # 9. Canidae annot_ref.fa + annot_strain_target.fa fixtures (when supplied)
        if args.annot_dir is not None:
            annot_ref = args.annot_dir / "annot_ref.fa"
            annot_qry = args.annot_dir / "annot_strain_target.fa"
            assert annot_ref.is_file() and annot_qry.is_file()
            checks += verify_nucmer_pipeline("canidae_annot_t4", stock_bin, kd_bin, annot_ref, annot_qry, tmp, threads=4, exact_delta_order=False)

    print(f"\nAll {checks} / {checks} kd-mummer4 differential parity checks PASSED with 0 diffs.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
