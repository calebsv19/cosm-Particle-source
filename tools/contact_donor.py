"""Verify and load the pinned, Apache-licensed Collide contact export."""
import os
import hashlib
import json
from pathlib import Path
import tarfile
COMMIT = '245f97ec5960018c0b7f6105f59ab5708bfe0d5c'
PINS = {'src/physics/collision3d/collision_shapes_3d.h': '24d6ec10f2b18349ea372b6ad94837e3eddb93cb453316bb4ae4da49a07ab0b8', 'src/physics/collision3d/collision_shapes_3d.c': '60d5342e8b146a040aad76133ad5beb5b2a7ed439b76eeeb146e7375acccba07', 'src/physics/collision3d/collision_geometry_3d.h': 'ef4467fb7061157c98695f5bd20bcf68e5751d68ceb4322364ea336f84651608', 'src/physics/collision3d/collision_geometry_3d.c': '115f09205afe487f4cd9241d1f3ae02c1cb506251ad32f4ca79a28d2fe483f9d', 'src/physics/collision3d/collision_manifold_3d.h': 'bb2bee1540cdd3706fffec36be18493c62c37a2be68d23ba411786cac4848d91', 'src/physics/collision3d/collision_manifold_3d.c': '68c58a87dcfac21b1e5d5cdaa74015df5bcf90f7066f9ac4b2af8a25055524e3', 'src/physics/collision3d/collision_contacts_3d.h': '4f9367ea3746858f3c4ca4098803ae1af0ae85feb827a865b7c389f02d70d859', 'src/physics/collision3d/collision_contacts_3d.c': '2b0b825e7cb13533ec502c0a77bfcd85ddf3e9fe126519c323a1428bd2386bdd', 'src/physics/rigid3d/rigid_body_3d.h': '0b72ca91594f3c668f8a7a34defeb065fb7de603690834614ec4e0acc1d7fd21', 'src/physics/rigid3d/rigid_body_3d.c': '86f3539a588690457552b8db35ba234a06c0a9ac2c2da60ef4b57687c9b7433e', 'src/physics/rigid3d/rigid_contact_point_solver_3d.h': '85272e0e5123dadda0a2c78bddaf60235776549f3d564bf4e7ad403b01c088d2', 'src/physics/rigid3d/rigid_contact_point_solver_3d.c': '669f86819c03fcbed0f65f5b2ec116ea765100bd76a14573617d65a3c22d813e', 'src/physics/rigid3d/rigid_contact_persistence_3d.h': '59365ed1b457299f6cad4be95bcd9f6fc4753e5ac543e21c1af0b77f942a578d', 'src/physics/rigid3d/rigid_contact_persistence_3d.c': '3ad06738b7cec72c5e448a618162ef8c477d34e75f848ac89d9f49838a2eab50', 'src/physics/collision3d/collision_convex_manifold_3d.c': 'efaff0ad9dcbaf4091b782e2e7d43c0eff8f8821f28f71a1b5b8fe7fd44e4563', 'src/physics/collision3d/collision_convex_manifold_3d.h': '09766e4e977a9d9c2d5b4bfc460897b5f12242717b5450fbf622e7eb18d98023', 'src/physics/collision3d/collision_convex_penetration_3d.h': '1b4a888f7f3d3304e7d60d6a68a8bf375d129f0865f78431383085a23ecdda20', 'src/physics/collision3d/collision_gjk_3d.h': '092a178b8ddbbbd6c43445c3aad906f6d8f80bf2134efc58339e87cf0cb0c3b1', 'src/physics/collision3d/collision_convex_asset_3d.h': '485e9b56dc37178f4880e87678c2105c9c74e7b533ba1b5d8e474c93131e9e7f', 'src/physics/collision3d/collision_polyhedron_mass_3d.h': '036997ac049b280ba0eb51b5a05f3ba1773d22266e90a6ee9b10d908c32c2693', 'src/physics/collision3d/collision_mesh_source_3d.h': 'a1ffc681799a7ad8cbed85724168c40d5f87176e6c647681d121aa68dbda2452', 'src/physics/collision3d/collision_convex_hull_3d.h': '39f4da9fee57de62a5b47bbc3d43482776fff914530460cff34441a46af0a51c', 'src/physics/rigid3d/rigid_convex_contact_cache_3d.c': 'a240a37b53e2d10a207e92e12377bf8b1137f2bfcd459fe1277c05914ee0a8fe', 'src/physics/rigid3d/rigid_convex_contact_cache_3d.h': '1bfe86dd822938b2a522d9ba11b7a0c7810c836f1ceb3f47284a299484678e96', 'src/physics/rigid3d/rigid_convex_manifold_solver_3d.c': '3b821910c21cf8215215e2eee15e069e8a03c42566e1af207bce94b4f05bfad3', 'src/physics/rigid3d/rigid_convex_manifold_solver_3d.h': 'f778e54bc905353af4d3cd54ced9f77b70bc2efbd0dba1f2c7639c991d3ce1b3'}

SHARED_COMMIT = 'ba91a3b4f5f0df4f980af5541c99b6a0328b8255'
SHARED_HEADERS = {'core/core_mesh_asset/include/core_mesh_asset.h': '851776e5856ffbcb1e7a67db6595354e1740e7fdb149d389a254f47b22149302', 'core/core_units/include/core_units.h': '510f95d191dcf96848cd96c7857e2b205b3b5feee5d5de0b007528d7e88477c8', 'core/core_base/include/core_base.h': 'fc2ea14b5cac03ae962483caafcec17f9e62d89972a9c44a66d598f876dd2b9f', 'core/core_object/include/core_object.h': 'b471125e754a1f5e5b67a933b0b920b328c7598d4e45d36e63212b32e7a07c9c'}
VALIDATOR = 'generated/manifold_validate.c'
VALIDATOR_SHA256 = '961f079566d26a8f90113fc285a6d6a6a7eca4cd0a7c6ebfed2f71b8906fd4d4'
# The archive binds these two solver files to the reviewed candidate hashes.
PINS.update({
    'src/physics/rigid3d/rigid_convex_manifold_solver_3d.c': '36f4983a9eafacccdc9a4d032fe0180b6d968bc67147d75dc7516f6c8ca32836',
    'src/physics/rigid3d/rigid_convex_manifold_solver_3d.h': '785be6e880232289dc4eb1085fa670c47d7741e61710a1b2bf3a5044bb7d314c',
})
CANDIDATE_ID = '3d3656ea72ddae71c0d82d154f5e3dbe72c7bccde744dbe6770465d2efbfe8e6'


def archive_manifest():
    """Describe the exact inputs covered by the contact export."""
    return {
        'collide_parent_commit': COMMIT,
        'frozen_candidate_manifest_sha256': CANDIDATE_ID,
        'files': {**PINS, VALIDATOR: VALIDATOR_SHA256},
        'public_shared_headers': {'commit': SHARED_COMMIT, 'sha256': SHARED_HEADERS},
    }


def archive_metadata_files():
    repository = Path(__file__).resolve().parents[1]
    metadata = {
        'LICENSE': (repository / 'LICENSE').read_bytes(),
        'NOTICE': (repository / 'licenses/collide-contact-NOTICE').read_bytes(),
    }
    manifest = archive_manifest()
    manifest.update(
        schema='particle-collide-contact-source/v2',
        license='Apache-2.0',
        license_files_sha256={
            name: hashlib.sha256(raw).hexdigest() for name, raw in metadata.items()
        },
    )
    metadata['MANIFEST.json'] = (json.dumps(manifest, indent=2, sort_keys=True) + '\n').encode()
    return metadata


def read_archive(path):
    """Load exact regular files without extracting any archive paths."""
    expected = archive_manifest()['files']
    paths = {'source/' + name: name for name in expected}
    licensed_metadata = archive_metadata_files()
    path = Path(path)
    budget = 1024 * 1024
    if (not path.is_absolute() or path.resolve() != path or not path.is_file()
            or path.stat().st_size > budget):
        raise ValueError('contact source archive must be a bounded regular file at an absolute path')
    found = set()
    data = {}
    metadata = {}
    with tarfile.open(path, mode='r|gz') as archive:
        for member in archive:
            name = member.name
            if (name in found or (name not in licensed_metadata and name not in paths)
                    or not member.isfile() or member.size <= 0 or member.size > budget):
                raise ValueError('unexpected contact source archive member: ' + name)
            found.add(name)
            budget -= member.size
            with archive.extractfile(member) as stream:
                raw = stream.read()
            if name in licensed_metadata:
                metadata[name] = raw
            else:
                relative = paths[name]
                if hashlib.sha256(raw).hexdigest() != expected[relative]:
                    raise ValueError('contact source archive digest drift: ' + relative)
                data[relative] = raw
    if len(data) != len(paths):
        raise ValueError('contact source archive is incomplete')
    if metadata != licensed_metadata:
        raise ValueError('contact source archive manifest, license, or notice differs from the pinned metadata')
    return data


def packaged_candidate_data(workspace, archive):
    data = read_archive(archive)
    for name, digest in SHARED_HEADERS.items():
        value = (workspace / 'shared' / name).read_bytes()
        if hashlib.sha256(value).hexdigest() != digest:
            raise ValueError('public shared type-header digest drift: ' + name)
        data['src/' + Path(name).name] = value
    return data

def validate_export(root):
    if root.is_symlink() or not root.is_dir():
        raise RuntimeError('invalid contact donor root')
    files = {}
    for p in root.rglob('*'):
        if p.is_symlink() or not (p.is_file() or p.is_dir()):
            raise RuntimeError('unexpected contact donor entry')
        if p.is_file(): files[str(p.relative_to(root))] = hashlib.sha256(p.read_bytes()).hexdigest()
    expected=dict(PINS); expected[VALIDATOR]=VALIDATOR_SHA256
    expected.update({'src/'+Path(n).name:h for n,h in SHARED_HEADERS.items()})
    if files != expected: raise RuntimeError('contact donor export drift')

def prepare(workspace, output):
    archive_name = 'particle-collide-contact-v0.1.1-apache-2.0.tar.gz'
    bundled = Path(__file__).resolve().parents[1] / 'third_party' / 'collide-contact' / archive_name
    archive = Path(os.environ.get('PARTICLE_SIM_CONTACT_ARCHIVE', str(bundled)))
    data = packaged_candidate_data(workspace, archive)
    root = output / 'contact-donor'
    if root.exists(): validate_export(root)
    else:
        root.mkdir()
        for name, value in data.items():
            dest = root / name; dest.parent.mkdir(parents=True, exist_ok=True); dest.write_bytes(value)
        validate_export(root)
    sources = [str(root / name) for name in PINS if name.endswith('.c') and 'persistence' not in name and 'collision_convex_manifold_3d.c' not in name] + [str(root / VALIDATOR)]
    candidate = {'manifest_sha256': CANDIDATE_ID, 'archive': archive.name}
    source_kind = 'licensed_contact_archive'
    return root, sources, {'commit': COMMIT, 'base_commit': COMMIT, 'source_kind': source_kind, 'candidate': candidate, 'sha256': PINS, 'root': str(root), 'header_dependencies': {'commit': SHARED_COMMIT, 'sha256': SHARED_HEADERS}, 'generated_sha256': {VALIDATOR: VALIDATOR_SHA256}, 'sources': [str(Path(n).relative_to(root)) for n in sources]}
