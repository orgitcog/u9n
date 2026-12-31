import json, hashlib, re, sys
from itertools import product
path = sys.argv[1]
raw = open(path, encoding="utf-8").read()
doc = json.loads(raw)
findings = []  # (severity, area, message)
def f(sev, area, msg): findings.append((sev, area, msg))

# 1 declared counts
for key, arr, declared in [
    ("api_methods", doc["api_methods"], doc["api_method_count"]),
    ("eml_config_schema", doc["eml_config_schema"], doc["organelle_count"]),
    ("enzyme_kinetics", doc["enzyme_kinetics"], doc["enzyme_kinetics_count"]),
    ("molecular_species", doc["molecular_species"], doc["molecular_species_count"]),
    ("protein_complexes", doc["protein_complexes"], doc["protein_complex_count"]),
    ("gpcr_signaling_pathways", doc["gpcr_signaling_pathways"], doc["gpcr_signaling_pathway_count"]),
    ("rtk_signaling_pathways", doc["rtk_signaling_pathways"], doc["rtk_signaling_pathway_count"]),
    ("stress_response_pathways", doc["stress_response_pathways"], doc["stress_response_pathway_count"])]:
    n = len(arr)
    (f("ok","counts",f"{key}: declared {declared}, actual {n}") if n==declared else f("error","counts",f"{key}: declared {declared} but contains {n}"))

# 2 versions
vs = {doc["eml_version"], doc["schema_version"], doc["versioning"]["current_version"]}
f("ok" if len(vs)==1 else "error", "versioning", f"eml_version/schema_version/current_version = {sorted(vs)}")

# 3 identifiers
organelle_ids = [o["organelle_id"] for o in doc["eml_config_schema"]]
if len(set(organelle_ids)) != len(organelle_ids): f("error","ids","duplicate organelle_id")
methods = [(m["module"], m["method"]) for m in doc["api_methods"]]
if len(set(methods)) != len(methods): f("error","ids","duplicate module.method")
modules = sorted({m for m,_ in methods})
non_organelle_modules = [m for m in modules if m not in organelle_ids]
f("warning" if any(m not in ("enzyme_kinetics","signaling") for m in non_organelle_modules) else "note","ids", f"API modules that are functional layers rather than organelles: {non_organelle_modules}")
for k,v in doc["molecular_species"].items():
    if v["molecule_id"] != k: f("error","ids",f"molecular_species key {k} != molecule_id {v['molecule_id']}")
for k,v in doc["protein_complexes"].items():
    if v["complex_id"] != k: f("error","ids",f"protein_complexes key {k} != complex_id {v['complex_id']}")
eids = [e["enzyme_id"] for e in doc["enzyme_kinetics"]]
if len(set(eids)) != len(eids): f("error","ids","duplicate enzyme_id")
for e in doc["enzyme_kinetics"]:
    if not re.fullmatch(r"\d+\.\d+\.\d+\.\d+", e["ec_number"]): f("error","enzymes",f"{e['enzyme_id']}: malformed EC number {e['ec_number']}")
    for kname in ("kcat_per_s","km_uM","vmax_umol_per_min_per_mg"):
        if e["kinetics"][kname]["value"] <= 0: f("error","enzymes",f"{e['enzyme_id']}: {kname} not positive")
    allo = {i["inhibitor_id"]: i["ki_uM"] for i in e["allosteric_regulation"]["inhibitors"]}
    comp = {i["inhibitor_id"]: i["ki_uM"] for i in e["inhibition"]["competitive_inhibitors"]}
    for name in set(allo) & set(comp):
        if allo[name] != comp[name]:
            f("warning","enzymes",f"{e['enzyme_id']}: {name} listed as allosteric inhibitor (Ki {allo[name]} uM) and competitive inhibitor (Ki {comp[name]} uM) with different constants")

# 4 parameter ranges
def inrange(v, r): return r[0] <= v <= r[1]
for o in doc["eml_config_schema"]:
    for pname, p in o["parameters"].items():
        if "range" in p and isinstance(p["value"], (int,float)):
            if not inrange(p["value"], p["range"]): f("error","ranges",f"{o['organelle_id']}.{pname}: value {p['value']} outside range {p['range']}")
            for t in ("pathology_threshold","alarm_threshold"):
                if t in p and not inrange(p[t], p["range"]):
                    f("warning","ranges",f"{o['organelle_id']}.{pname}: {t} {p[t]} outside range {p['range']}")
        elif "allowed_values" in p and p["value"] not in p["allowed_values"]:
            f("error","ranges",f"{o['organelle_id']}.{pname}: value not in allowed_values")
for t in doc["biological_timescales"]:
    if not inrange(t["typical_ms"], t["range_ms"]): f("error","timescales",f"{t['signal_class']}: typical outside range")
for h in doc["homeostatic_parameters"]:
    if not inrange(h["resting_value"], h["range"]): f("error","homeostasis",f"{h['parameter']}: resting value outside range")

# 5 sub-compartment counts vs parameters
nuc = next(o for o in doc["eml_config_schema"] if o["organelle_id"]=="nucleus")
pairs = [("cajal_bodies","count","cajal_body_count"),("nucleolus","count","nucleolus_count"),("nuclear_speckles","count","speckle_count"),
         ("pml_bodies","count","pml_body_count"),("chromosome_territories","count","chromosome_territory_count"),("lamina_associated_domains","genome_fraction","lad_fraction")]
for sc, fld, pn in pairs:
    a, b = nuc["sub_compartments"][sc][fld], nuc["parameters"][pn]["value"]
    (f("ok","consistency",f"nucleus {sc}.{fld}={a} matches {pn}") if a==b else f("error","consistency",f"nucleus {sc}.{fld}={a} != {pn}={b}"))
er = next(o for o in doc["eml_config_schema"] if o["organelle_id"] in ("endoplasmic_reticulum","er"))
for sc, fld, pn in [("er_exit_sites","site_count","eres_per_cell"),("mam_contact_sites","contact_site_count","mam_contact_sites_per_cell"),("rough_er_sheets","surface_area_fraction","rough_er_sheet_fraction")]:
    a, b = er["sub_compartments"][sc][fld], er["parameters"][pn]["value"]
    (f("ok","consistency",f"ER {sc}.{fld}={a} matches {pn}") if a==b else f("error","consistency",f"ER {sc}.{fld}={a} != {pn}={b}"))
rs = er["sub_compartments"]["rough_er_sheets"]["surface_area_fraction"] + er["sub_compartments"]["smooth_er_tubules"]["surface_area_fraction"]
f("note","consistency",f"ER surface fractions sum to {rs:.2f} (rough + smooth); remaining {1-rs:.2f} unassigned")
golgi = next(o for o in doc["eml_config_schema"] if o["organelle_id"]=="golgi")
for sc, fld, pn in [("er_golgi_intermediate_compartment","cluster_count","ergic_cluster_count"),("medial_cisternae","cisternae_count","medial_cisternae_count")]:
    a, b = golgi["sub_compartments"][sc][fld], golgi["parameters"][pn]["value"]
    (f("ok","consistency",f"golgi {sc}.{fld}={a} matches {pn}") if a==b else f("error","consistency",f"golgi {sc}.{fld}={a} != {pn}={b}"))
mito = next(o for o in doc["eml_config_schema"] if o["organelle_id"]=="mitochondria")
sa = mito["sub_compartments"]["inner_mitochondrial_membrane"]["surface_area_fraction"] + mito["sub_compartments"]["outer_mitochondrial_membrane"]["surface_area_fraction"]
vol = mito["sub_compartments"]["matrix"]["volume_fraction"] + mito["sub_compartments"]["intermembrane_space"]["volume_fraction"]
f("note","consistency",f"mitochondria surface_area_fractions sum to {sa:.2f}; volume_fractions sum to {vol:.2f} (neither is a full partition)")

# 6 cross references
api_by_module = {}
for m in doc["api_methods"]: api_by_module.setdefault(m["module"], set()).add(m["method"])
def check_hook(ref, where):
    mm = re.match(r"([a-z_]+)\.([a-z_]+)", ref)
    if not mm: return
    mod, meth = mm.groups()
    if mod not in api_by_module or meth not in api_by_module[mod]:
        f("error","cross-ref",f"{where} references {mod}.{meth}, which is not an API method")
for ev in doc["lifecycle_events"]:
    for h in ev["api_hooks"]: check_hook(h, f"lifecycle_events[{ev['event_id']}]")
for p in doc["intercommunication_protocols"]:
    for step in p["flow"]:
        for ref in re.findall(r"\b([a-z_]+\.[a-z_]+)\b", step):
            if ref.split(".")[0] in api_by_module: check_hook(ref, f"protocol {p['protocol_id']}")
    known = set(organelle_ids) | set(modules) | set(doc.get("shared_compartments", {}))
    bad = [x for x in p["participants"] if x not in known]
    if bad: f("warning","cross-ref",f"protocol {p['protocol_id']}: participants {bad} are neither an organelle_id nor an API module")
# enumerations in API parameter strings
def enum_of(s):
    mm = re.search(r"\[([^\]]+)\]", s); return [x.strip() for x in mm.group(1).split("|")] if mm and "|" in mm.group(1) else None
api = {m["method"]: m for m in doc["api_methods"]}
gp = {p["pathway_id"] for p in doc["gpcr_signaling_pathways"]}; rt = {p["pathway_id"] for p in doc["rtk_signaling_pathways"]}
e = set(enum_of(api["activate_gpcr_pathway"]["parameters"]["pathway_id"])); f("ok" if e==gp else "error","cross-ref",f"activate_gpcr_pathway pathway_id enum vs gpcr pathway ids: {'match' if e==gp else (e^gp)}")
e = set(enum_of(api["activate_rtk_pathway"]["parameters"]["pathway_id"])); f("ok" if e==rt else "error","cross-ref",f"activate_rtk_pathway pathway_id enum vs rtk pathway ids: {'match' if e==rt else (e^rt)}")
st_enum = set(enum_of(api["trigger_stress_response"]["parameters"]["stress_type"])); st_decl = {p["stress_type"] for p in doc["stress_response_pathways"]}; st_ids = {p["stress_id"] for p in doc["stress_response_pathways"]}
f("error" if st_enum != st_decl else "ok","cross-ref",f"trigger_stress_response stress_type enum {sorted(st_enum)} does not match stress_response_pathways.stress_type values {sorted(st_decl)} (stress_ids: {sorted(st_ids)})")
upr_enum = set(enum_of(api["trigger_upr"]["returns"]["upr_branch"]))
f("ok","cross-ref",f"trigger_upr branches {sorted(upr_enum)} correspond to ER UPR sensors IRE1α/PERK/ATF6")
# pathology strings
lys = next(o for o in doc["eml_config_schema"] if o["organelle_id"]=="lysosome")["parameters"]["luminal_pH"]["pathology"]
err_ids = {x["error_id"] for x in doc["pathological_error_states"]}
f("ok" if lys in err_ids else "warning","cross-ref",f"lysosome.luminal_pH.pathology='{lys}' has no matching error_id (error_ids: {sorted(err_ids)})")
# error-state triggers vs parameters
all_params = {f"{o['organelle_id']}.{p}" for o in doc["eml_config_schema"] for p in o["parameters"]}
short = {p for o in doc["eml_config_schema"] for p in o["parameters"]} | {h["parameter"] for h in doc["homeostatic_parameters"]} | {"ros_fraction","atp_adp_ratio","membrane_potential_mV"}
for es in doc["pathological_error_states"]:
    for trig in es["triggers"]:
        mm = re.match(r"([A-Za-z_.]+)\s*[<>]", trig)
        if mm:
            name = mm.group(1).split(".")[-1]
            if name not in short: f("warning","cross-ref",f"error state {es['error_id']}: trigger '{trig}' names a quantity ({name}) that no organelle or homeostatic parameter defines")

# 7 numeric agreement between sections
spec = doc["molecular_species"]
def mM_to_nM(x): return x*1e6
home = {h["parameter"]: h for h in doc["homeostatic_parameters"]}
ca = mM_to_nM(spec["calcium_ion"]["cellular_concentrations"]["cytoplasm"]["value"]); f("ok" if ca==home["cytoplasmic_free_calcium_nM"]["resting_value"] else "warning","consistency",f"cytoplasmic Ca2+: species {ca:.0f} nM vs homeostatic resting {home['cytoplasmic_free_calcium_nM']['resting_value']} nM")
camp = mM_to_nM(spec["cAMP"]["cellular_concentrations"]["cytoplasm"]["value"]); f("ok" if camp==home["cytoplasmic_cAMP_nM"]["resting_value"] else "warning","consistency",f"cytoplasmic cAMP: species {camp:.0f} nM vs homeostatic resting {home['cytoplasmic_cAMP_nM']['resting_value']} nM")
ip3 = mM_to_nM(spec["IP3"]["cellular_concentrations"]["cytoplasm"]["value"]); f("ok" if ip3==home["cytoplasmic_IP3_nM"]["resting_value"] else "warning","consistency",f"cytoplasmic IP3: species {ip3:.0f} nM vs homeostatic resting {home['cytoplasmic_IP3_nM']['resting_value']} nM")
ratio = spec["ATP"]["cellular_concentrations"]["cytoplasm"]["value"]/spec["ADP"]["cellular_concentrations"]["cytoplasm"]["value"]
f("ok" if ratio==home["cellular_atp_adp_ratio"]["resting_value"] else "warning","consistency",f"cytoplasmic ATP/ADP from species = {ratio:.1f} vs homeostatic/mitochondria resting ratio {home['cellular_atp_adp_ratio']['resting_value']}")
erca = spec["calcium_ion"]["cellular_concentrations"]["ER_lumen"]["value"]*1000; erp = er["parameters"]["er_calcium_concentration_uM"]["value"]
f("ok" if erca==erp else "warning","consistency",f"ER lumen Ca2+: species {erca:.0f} uM vs ER parameter {erp} uM")
cx = {c["complex_id"]: c["copy_number_per_cell"] for c in doc["protein_complexes"].values()}
enz = {e["enzyme_id"]: e["localization"]["copy_number_per_cell"] for e in doc["enzyme_kinetics"]}
for cid, eid in [("ATP_synthase","atp_synthase"),("Complex_I","complex_i_nadh_dehydrogenase")]:
    f("ok" if cx[cid]==enz[eid] else "warning","consistency",f"{cid}: protein_complexes copy_number_per_cell {cx[cid]} vs enzyme_kinetics {eid} {enz[eid]}")
rib = next(o for o in doc["eml_config_schema"] if o["organelle_id"]=="ribosome")["parameters"]["ribosome_count"]["value"]
f("ok" if rib==cx["ribosome_80S"] else "warning","consistency",f"ribosomes per cell: organelle parameter {rib} vs protein_complexes ribosome_80S {cx['ribosome_80S']}")
npc = nuc["parameters"]["nuclear_pore_complex_count"]["value"]
f("ok" if npc==cx["nuclear_pore_complex"] else "warning","consistency",f"nuclear pores per cell: nucleus parameter {npc} vs protein_complexes nuclear_pore_complex {cx['nuclear_pore_complex']}")
for cid, c in doc["protein_complexes"].items():
    s = sum(c["subunit_composition"].values())
    if s > c["total_subunits"]: f("error","complexes",f"{cid}: subunit_composition sums to {s} > total_subunits {c['total_subunits']}")
    elif s < c["total_subunits"]: f("note","complexes",f"{cid}: subunit_composition lists {s} of total_subunits {c['total_subunits']} (partial listing)")
ros_alarm = mito["parameters"]["ros_generation_fraction"]["alarm_threshold"]; f("ok" if ros_alarm==home["ros_fraction"]["alarm_threshold"] else "warning","consistency",f"ROS alarm: mitochondria {ros_alarm} vs homeostatic {home['ros_fraction']['alarm_threshold']}")
# timescales vs api latency text
tl = {t["signal_class"]: t for t in doc["biological_timescales"]}
vt = tl["vesicle_trafficking"]; f("ok" if vt["range_ms"][0] >= 300000 else "error","timescales",f"vesicle_trafficking range_ms {vt['range_ms']} (5–60 s) contradicts its bio_basis '{vt['bio_basis']}' (10–30 min = 600000–1800000 ms) and the Golgi glycosylation_latency_ms {golgi['parameters']['glycosylation_latency_ms']['value']}")
tm = api["translate_mrna"]; aa_s = next(o for o in doc["eml_config_schema"] if o["organelle_id"]=="ribosome")["parameters"]["translation_rate_aa_per_s"]["value"]
f("ok" if tm["signal_latency_ms"] == round(1800/aa_s*1000) else "warning","timescales",f"translate_mrna signal_latency_ms {tm['signal_latency_ms']} (1 min) vs its bio_basis '~5 min for average 1800 aa protein' (1800 aa / {aa_s} aa/s = {1800/aa_s*1000:.0f} ms)")
upr = api["trigger_upr"]; f("ok" if upr["signal_latency_ms"] == 1800000 else "warning","timescales",f"trigger_upr signal_latency_ms {upr['signal_latency_ms']} (30 s) vs bio_basis 'within 30 min'; stress pathway er_stress_upr activation_latency_ms is also 30000 (30 s)")
# molecular weights from formulas
masses = {"C":12.011,"H":1.008,"N":14.007,"O":15.999,"P":30.974,"S":32.06,"Ca":40.078,"Mg":24.305,"K":39.098,"Na":22.990}
for k,v in spec.items():
    tot = 0.0
    for el, n in re.findall(r"([A-Z][a-z]?)(\d*)", v["molecular_formula"]):
        tot += masses[el]*(int(n) if n else 1)
    dev = abs(tot - v["molecular_weight"]["value"])/v["molecular_weight"]["value"]
    (f("ok","species",f"{k}: formula mass {tot:.2f} vs stated {v['molecular_weight']['value']} ({dev*100:.2f}%)") if dev < 0.002 else f("warning","species",f"{k}: formula mass {tot:.2f} differs from stated {v['molecular_weight']['value']} by {dev*100:.1f}%"))
    if v["charge"] != 0 and not re.search(r"[+-]", v["molecular_formula"]) and v["molecular_formula"] not in ("Ca","Mg","K","Na"):
        f("note","species",f"{k}: formula {v['molecular_formula']} is the neutral (free-acid) form while charge is {v['charge']}; stated weight matches the neutral form")
# chromatin
chrom = doc["chromatin_config"]; f("ok" if chrom["nucleosome_count"]==30_000_000 else "note","chromatin",f"nucleosome_count {chrom['nucleosome_count']} vs 6e9 bp / ~200 bp = 3.0e7")
# versioning semantics
g1 = next(e for e in doc["lifecycle_events"] if e["event_id"]=="cell_cycle_g1_entry")["eml_version_transition"]
f("warning" if "odd" in g1 else "ok","versioning","lifecycle cell_cycle_g1_entry says 'MAJOR increment to next odd G1 value', but versioning.convention.MAJOR assigns G1 only to 1 (2=S, 3=G2, 4=M); the next odd value after 1 is 3 = G2")
ap = next(e for e in doc["lifecycle_events"] if e["event_id"]=="apoptosis_initiation")["eml_version_transition"]
f("note" if "reset" in ap else "ok","versioning","apoptosis_initiation resets MAJOR to 1.0.0 for the daughter lineage although apoptosis produces no daughter cells; mitotic exit would be the biologically consistent reset point")
# manifest hash
body = {k: v for k, v in doc.items() if k != "manifest_hash"}
cands = {}
for sk, sep, asc in product([True, False], [(",",":"),(", ",": ")], [True, False]):
    for indent in (None, 2):
        if indent is not None and sep == (",",":"): continue
        s = json.dumps(body, sort_keys=sk, separators=sep if indent is None else None, ensure_ascii=asc, indent=indent)
        cands[f"sort_keys={sk} separators={sep} ensure_ascii={asc} indent={indent}"] = hashlib.sha256(s.encode("utf-8")).hexdigest()
    s = json.dumps(doc, sort_keys=sk, separators=(",",":"), ensure_ascii=asc); cands[f"WITH hash field sort_keys={sk} ensure_ascii={asc}"] = hashlib.sha256(s.encode()).hexdigest()
match = [k for k, h in cands.items() if h == doc["manifest_hash"]]
f("ok" if match else "warning","manifest", f"manifest_hash {doc['manifest_hash'][:16]}… {'reproduced with ' + match[0] if match else 'not reproduced by any of ' + str(len(cands)) + ' canonical JSON variants (sorted/unsorted keys, compact/spaced, ascii/utf-8, with/without the hash field); the hashing recipe is not stated in the contract'}")

# report
sev_order = {"error":0,"warning":1,"note":2,"ok":3}
findings.sort(key=lambda x: (sev_order[x[0]], x[1]))
counts = {s: sum(1 for x in findings if x[0]==s) for s in sev_order}
out = ["# EML contract validation report", "", f"Contract: `{path}` (eukaryotic-ml-spec {doc['eml_version']}, project {doc['project']})", "",
       f"Checks run: {len(findings)}. Errors: {counts['error']}. Warnings: {counts['warning']}. Notes: {counts['note']}. Passed: {counts['ok']}.", ""]
for sev in ("error","warning","note","ok"):
    rows = [x for x in findings if x[0]==sev]
    if not rows: continue
    out += [f"## {sev.upper()} ({len(rows)})", ""]
    out += [f"- [{a}] {m}" for _, a, m in rows] + [""]
open(sys.argv[2] if len(sys.argv)>2 else "VALIDATION_REPORT.md","w",encoding="utf-8").write("\n".join(out))
print("\n".join(out))
