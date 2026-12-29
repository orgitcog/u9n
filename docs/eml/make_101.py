import json, hashlib, copy, sys
src = json.load(open(sys.argv[1], encoding="utf-8"))
d = copy.deepcopy(src)
log = []
def org(oid): return next(o for o in d["eml_config_schema"] if o["organelle_id"]==oid)
def api(name): return next(m for m in d["api_methods"] if m["method"]==name)

# E1 stress_type vocabulary: the API enum becomes canonical, pathways adopt it
remap = {"thermal":"heat_shock","hypoxic":"hypoxia","oxidative":"oxidative","genotoxic":"genotoxic","proteotoxic":"er_stress"}
for p in d["stress_response_pathways"]:
    old = p["stress_type"]; p["stress_type"] = remap[old]
    if old != p["stress_type"]: log.append(f"stress_response_pathways[{p['stress_id']}].stress_type: '{old}' -> '{p['stress_type']}' (align with trigger_stress_response enum)")

# E2 vesicle trafficking timescale was mis-scaled ~100x
t = next(t for t in d["biological_timescales"] if t["signal_class"]=="vesicle_trafficking")
t["range_ms"] = [300000, 1800000]; t["typical_ms"] = 600000
log.append("biological_timescales[vesicle_trafficking]: range_ms [5000,60000] -> [300000,1800000], typical_ms 10000 -> 600000 (5–30 min per its own bio_basis; matches golgi.glycosylation_latency_ms and route_cargo latency)")

# E3 ATP synthase subunit arithmetic
c = d["protein_complexes"]["ATP_synthase"]; c["total_subunits"] = 20
log.append("protein_complexes[ATP_synthase].total_subunits: 16 -> 20 (sum of the listed core composition a1 b2 c8 α3 β3 γ δ ε)")

# W duplicates: one value per quantity
d["protein_complexes"]["ribosome_80S"]["copy_number_per_cell"] = 4000000
d["protein_complexes"]["ribosome_80S"]["bio_basis"] = "Protein synthesis machine; ~4 million per cell (matches ribosome.ribosome_count); 5-20 aa/s."
log.append("protein_complexes[ribosome_80S].copy_number_per_cell: 10000000 -> 4000000 (= ribosome.ribosome_count)")
d["protein_complexes"]["nuclear_pore_complex"]["copy_number_per_cell"] = 2000
log.append("protein_complexes[nuclear_pore_complex].copy_number_per_cell: 3000 -> 2000 (= nucleus.nuclear_pore_complex_count)")
for eid, n in (("atp_synthase",1000000),("complex_i_nadh_dehydrogenase",500000)):
    e = next(e for e in d["enzyme_kinetics"] if e["enzyme_id"]==eid); old = e["localization"]["copy_number_per_cell"]; e["localization"]["copy_number_per_cell"] = n
    log.append(f"enzyme_kinetics[{eid}].localization.copy_number_per_cell: {old} -> {n} (= protein_complexes copy number; 800 mitochondria x 5000 OXPHOS complexes = 4e6 total)")
sp = d["molecular_species"]
sp["cAMP"]["cellular_concentrations"]["cytoplasm"]["value"] = 0.0002; log.append("molecular_species[cAMP].cytoplasm: 0.001 mM -> 0.0002 mM (= homeostatic resting 200 nM)")
sp["IP3"]["cellular_concentrations"]["cytoplasm"]["value"] = 0.00001; log.append("molecular_species[IP3].cytoplasm: 0.0001 mM -> 0.00001 mM (= homeostatic resting 10 nM)")
sp["calcium_ion"]["cellular_concentrations"]["ER_lumen"]["value"] = 0.3; log.append("molecular_species[calcium_ion].ER_lumen: 0.5 mM -> 0.3 mM (= er.er_calcium_concentration_uM 300)")
sp["ADP"]["cellular_concentrations"]["cytoplasm"]["value"] = 0.6; log.append("molecular_species[ADP].cytoplasm: 0.3 mM -> 0.6 mM (ATP 3.0 / ADP 0.6 = resting atp_adp_ratio 5.0)")

# W identifiers: the ER organelle takes the id every other section already uses
er = org("endoplasmic_reticulum"); er["organelle_id"] = "er"
log.append("eml_config_schema[endoplasmic_reticulum].organelle_id: 'endoplasmic_reticulum' -> 'er' (the id used by api_methods.module, energy_currency.consumption_sites, snapshot organelle_states and protocol participants)")

# W cytoplasm participant declared
d["shared_compartments"] = {"cytoplasm": {"computational_analog": "shared_memory_and_message_bus", "description": "Cytosol: the shared medium in which second messengers diffuse and kinase cascades run; not an organelle, so it carries no parameters of its own.", "referenced_by": ["intercommunication_protocols.participants", "intercommunication_protocols.flow"]}}
log.append("added shared_compartments.cytoplasm so that protocol participants resolve to a declared compartment")

# W lysosome pathology id
org("lysosome")["parameters"]["luminal_pH"]["pathology"] = "lysosomal_storage_disease"
log.append("lysosome.luminal_pH.pathology: 'lysosomal_dysfunction_storage_disease' -> 'lysosomal_storage_disease' (= pathological_error_states.error_id)")

# W undefined trigger quantity
org("nucleus")["parameters"]["unrepaired_dsb_count"] = {"bio_basis": "γH2AX/53BP1 foci counts; >10 persistent DSBs sustain p53-dependent arrest (Jackson & Bartek 2009)", "computational_analog": "uncorrected_parity_error_count", "pathology_threshold": 10, "range": [0, 1000], "unit": "lesions", "value": 0}
log.append("nucleus.unrepaired_dsb_count added (value 0, range [0,1000], pathology_threshold 10): the quantity used by pathological_error_states[dna_damage_checkpoint_failure].triggers")

# W hexokinase G6P constants
hk = next(e for e in d["enzyme_kinetics"] if e["enzyme_id"]=="hexokinase_1")
for i in hk["inhibition"]["competitive_inhibitors"]:
    if i["inhibitor_id"]=="glucose_6_phosphate": i["ki_uM"] = 50.0
log.append("enzyme_kinetics[hexokinase_1].inhibition.competitive_inhibitors[glucose_6_phosphate].ki_uM: 100 -> 50 (one Ki for the same inhibitor in both blocks)")

# W cytochrome c threshold below range
p = org("mitochondria")["parameters"]["ims_cytochrome_c_concentration_uM"]; p["range"] = [10.0, 2000]
log.append("mitochondria.ims_cytochrome_c_concentration_uM.range: [100,2000] -> [10,2000] so the release pathology_threshold 50 lies inside the range")

# W latencies vs their basis text
api("translate_mrna")["signal_latency_ms"] = 300000; log.append("api translate_mrna.signal_latency_ms: 60000 -> 300000 (1800 aa / 6 aa/s)")
api("trigger_upr")["signal_latency_ms"] = 1800000; log.append("api trigger_upr.signal_latency_ms: 30000 -> 1800000 (30 min per its bio_basis)")
s = next(s for s in d["stress_response_pathways"] if s["stress_id"]=="er_stress_upr"); s["kinetics"]["activation_latency_ms"] = 1800000
log.append("stress_response_pathways[er_stress_upr].kinetics.activation_latency_ms: 30000 -> 1800000 (same correction)")

# W/N versioning text
ev = {e["event_id"]: e for e in d["lifecycle_events"]}
ev["cell_cycle_g1_entry"]["eml_version_transition"] = "MAJOR set to 1 (G1) for the new cycle; see versioning.convention.MAJOR"
log.append("lifecycle_events[cell_cycle_g1_entry].eml_version_transition reworded: 'next odd G1 value' resolved to 3 = G2 under the MAJOR table")
ev["apoptosis_initiation"]["eml_version_transition"] = "Version sequence terminated; final state snapshot retained (apoptosis yields no daughter lineage)"
log.append("lifecycle_events[apoptosis_initiation].eml_version_transition reworded: apoptosis produces no daughter cells to reset a lineage for")

# version bump + changelog
for k in ("eml_version","schema_version"): d[k] = "1.0.1"
d["versioning"]["current_version"] = "1.0.1"
d["changelog"] = [{"version": "1.0.1", "kind": "PATCH (parameter_recalibration)", "summary": "Internal consistency fixes found by contract validation; no API method added or removed.", "changes": log}]
# hash with the recipe that reproduces 1.0.0
body = {k: v for k, v in d.items() if k != "manifest_hash"}
d["manifest_hash"] = hashlib.sha256(json.dumps(body, sort_keys=True, separators=(",",":"), ensure_ascii=False).encode("utf-8")).hexdigest()
json.dump(d, open(sys.argv[2],"w",encoding="utf-8"), indent=2, ensure_ascii=False, sort_keys=True)
print(len(log), "changes;", "hash", d["manifest_hash"])
# verify 1.0.0 recipe still reproduces
b0 = {k:v for k,v in src.items() if k!="manifest_hash"}
assert hashlib.sha256(json.dumps(b0, sort_keys=True, separators=(",",":"), ensure_ascii=False).encode()).hexdigest()==src["manifest_hash"]
