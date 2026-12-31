# EML contract validation report

Contract: `/home/user/eml/eml-spec-1.0.0.json` (eukaryotic-ml-spec 1.0.0, project x86ml)

Checks run: 80. Errors: 3. Warnings: 21. Notes: 16. Passed: 40.

## ERROR (3)

- [complexes] ATP_synthase: subunit_composition sums to 20 > total_subunits 16
- [cross-ref] trigger_stress_response stress_type enum ['er_stress', 'genotoxic', 'heat_shock', 'hypoxia', 'oxidative'] does not match stress_response_pathways.stress_type values ['genotoxic', 'hypoxic', 'oxidative', 'proteotoxic', 'thermal'] (stress_ids: ['er_stress_upr', 'genotoxic_stress_response', 'heat_shock_response', 'hypoxia_response', 'oxidative_stress_response'])
- [timescales] vesicle_trafficking range_ms [5000, 60000] (5–60 s) contradicts its bio_basis 'ER→cis-Golgi ~10 min; Golgi→PM ~5–20 min in constitutive secretion.' (10–30 min = 600000–1800000 ms) and the Golgi glycosylation_latency_ms 600000.0

## WARNING (21)

- [consistency] cytoplasmic cAMP: species 1000 nM vs homeostatic resting 200 nM
- [consistency] cytoplasmic IP3: species 100 nM vs homeostatic resting 10 nM
- [consistency] cytoplasmic ATP/ADP from species = 10.0 vs homeostatic/mitochondria resting ratio 5.0
- [consistency] ER lumen Ca2+: species 500 uM vs ER parameter 300.0 uM
- [consistency] ATP_synthase: protein_complexes copy_number_per_cell 1000000 vs enzyme_kinetics atp_synthase 100000
- [consistency] Complex_I: protein_complexes copy_number_per_cell 500000 vs enzyme_kinetics complex_i_nadh_dehydrogenase 50000
- [consistency] ribosomes per cell: organelle parameter 4000000 vs protein_complexes ribosome_80S 10000000
- [consistency] nuclear pores per cell: nucleus parameter 2000 vs protein_complexes nuclear_pore_complex 3000
- [cross-ref] protocol rtk_growth_factor_signaling: participants ['cytoplasm'] are neither an organelle_id nor an API module
- [cross-ref] protocol gpcr_second_messenger_cascade: participants ['cytoplasm'] are neither an organelle_id nor an API module
- [cross-ref] protocol insulin_metabolic_signaling: participants ['cytoplasm'] are neither an organelle_id nor an API module
- [cross-ref] protocol hypoxia_adaptation_response: participants ['cytoplasm'] are neither an organelle_id nor an API module
- [cross-ref] protocol oxidative_stress_antioxidant_response: participants ['cytoplasm'] are neither an organelle_id nor an API module
- [cross-ref] lysosome.luminal_pH.pathology='lysosomal_dysfunction_storage_disease' has no matching error_id (error_ids: ['cytoskeletal_disintegration', 'dna_damage_checkpoint_failure', 'er_stress_chronic_upr', 'lysosomal_storage_disease', 'mitochondrial_dysfunction'])
- [cross-ref] error state dna_damage_checkpoint_failure: trigger 'unrepaired_dsb_count > 10' names a quantity (unrepaired_dsb_count) that no organelle or homeostatic parameter defines
- [enzymes] hexokinase_1: glucose_6_phosphate listed as allosteric inhibitor (Ki 50.0 uM) and competitive inhibitor (Ki 100.0 uM) with different constants
- [ids] API modules that are functional layers rather than organelles: ['enzyme_kinetics', 'er', 'signaling']
- [ranges] mitochondria.ims_cytochrome_c_concentration_uM: pathology_threshold 50.0 outside range [100, 2000]
- [timescales] translate_mrna signal_latency_ms 60000 (1 min) vs its bio_basis '~5 min for average 1800 aa protein' (1800 aa / 6.0 aa/s = 300000 ms)
- [timescales] trigger_upr signal_latency_ms 30000 (30 s) vs bio_basis 'within 30 min'; stress pathway er_stress_upr activation_latency_ms is also 30000 (30 s)
- [versioning] lifecycle cell_cycle_g1_entry says 'MAJOR increment to next odd G1 value', but versioning.convention.MAJOR assigns G1 only to 1 (2=S, 3=G2, 4=M); the next odd value after 1 is 3 = G2

## NOTE (16)

- [complexes] Complex_I: subunit_composition lists 10 of total_subunits 45 (partial listing)
- [complexes] nuclear_pore_complex: subunit_composition lists 88 of total_subunits 500 (partial listing)
- [complexes] proteasome_26S: subunit_composition lists 3 of total_subunits 33 (partial listing)
- [complexes] ribosome_80S: subunit_composition lists 2 of total_subunits 80 (partial listing)
- [complexes] spliceosome: subunit_composition lists 5 of total_subunits 150 (partial listing)
- [consistency] ER surface fractions sum to 0.95 (rough + smooth); remaining 0.05 unassigned
- [consistency] mitochondria surface_area_fractions sum to 0.90; volume_fractions sum to 0.75 (neither is a full partition)
- [species] ADP: formula C10H15N5O10P2 is the neutral (free-acid) form while charge is -3; stated weight matches the neutral form
- [species] ATP: formula C10H16N5O13P3 is the neutral (free-acid) form while charge is -4; stated weight matches the neutral form
- [species] IP3: formula C6H15O15P3 is the neutral (free-acid) form while charge is -6; stated weight matches the neutral form
- [species] NADH: formula C21H29N7O14P2 is the neutral (free-acid) form while charge is -2; stated weight matches the neutral form
- [species] NAD_oxidized: formula C21H27N7O14P2 is the neutral (free-acid) form while charge is -1; stated weight matches the neutral form
- [species] acetyl_CoA: formula C23H38N7O17P3S is the neutral (free-acid) form while charge is -4; stated weight matches the neutral form
- [species] cAMP: formula C10H12N5O6P is the neutral (free-acid) form while charge is -1; stated weight matches the neutral form
- [species] pyruvate: formula C3H4O3 is the neutral (free-acid) form while charge is -1; stated weight matches the neutral form
- [versioning] apoptosis_initiation resets MAJOR to 1.0.0 for the daughter lineage although apoptosis produces no daughter cells; mitotic exit would be the biologically consistent reset point

## OK (40)

- [chromatin] nucleosome_count 30000000 vs 6e9 bp / ~200 bp = 3.0e7
- [consistency] nucleus cajal_bodies.count=3 matches cajal_body_count
- [consistency] nucleus nucleolus.count=2 matches nucleolus_count
- [consistency] nucleus nuclear_speckles.count=25 matches speckle_count
- [consistency] nucleus pml_bodies.count=10 matches pml_body_count
- [consistency] nucleus chromosome_territories.count=46 matches chromosome_territory_count
- [consistency] nucleus lamina_associated_domains.genome_fraction=0.35 matches lad_fraction
- [consistency] ER er_exit_sites.site_count=300 matches eres_per_cell
- [consistency] ER mam_contact_sites.contact_site_count=500 matches mam_contact_sites_per_cell
- [consistency] ER rough_er_sheets.surface_area_fraction=0.6 matches rough_er_sheet_fraction
- [consistency] golgi er_golgi_intermediate_compartment.cluster_count=50 matches ergic_cluster_count
- [consistency] golgi medial_cisternae.cisternae_count=3 matches medial_cisternae_count
- [consistency] cytoplasmic Ca2+: species 100 nM vs homeostatic resting 100 nM
- [consistency] ROS alarm: mitochondria 0.03 vs homeostatic 0.03
- [counts] api_methods: declared 30, actual 30
- [counts] eml_config_schema: declared 8, actual 8
- [counts] enzyme_kinetics: declared 12, actual 12
- [counts] molecular_species: declared 13, actual 13
- [counts] protein_complexes: declared 6, actual 6
- [counts] gpcr_signaling_pathways: declared 5, actual 5
- [counts] rtk_signaling_pathways: declared 4, actual 4
- [counts] stress_response_pathways: declared 5, actual 5
- [cross-ref] activate_gpcr_pathway pathway_id enum vs gpcr pathway ids: match
- [cross-ref] activate_rtk_pathway pathway_id enum vs rtk pathway ids: match
- [cross-ref] trigger_upr branches ['atf6', 'ire1', 'perk'] correspond to ER UPR sensors IRE1α/PERK/ATF6
- [manifest] manifest_hash e479c95a51fb85b8… reproduced with sort_keys=True separators=(',', ':') ensure_ascii=False indent=None
- [species] ADP: formula mass 427.20 vs stated 427.2 (0.00%)
- [species] ATP: formula mass 507.18 vs stated 507.18 (0.00%)
- [species] IP3: formula mass 420.09 vs stated 420.1 (0.00%)
- [species] NADH: formula mass 665.45 vs stated 665.44 (0.00%)
- [species] NAD_oxidized: formula mass 663.43 vs stated 663.43 (0.00%)
- [species] acetyl_CoA: formula mass 809.57 vs stated 809.57 (0.00%)
- [species] cAMP: formula mass 329.21 vs stated 329.21 (0.00%)
- [species] calcium_ion: formula mass 40.08 vs stated 40.08 (0.00%)
- [species] glucose: formula mass 180.16 vs stated 180.16 (0.00%)
- [species] magnesium_ion: formula mass 24.30 vs stated 24.31 (0.02%)
- [species] potassium_ion: formula mass 39.10 vs stated 39.1 (0.01%)
- [species] pyruvate: formula mass 88.06 vs stated 88.06 (0.00%)
- [species] sodium_ion: formula mass 22.99 vs stated 22.99 (0.00%)
- [versioning] eml_version/schema_version/current_version = ['1.0.0']
