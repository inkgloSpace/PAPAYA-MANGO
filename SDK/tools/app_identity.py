"""Application identity policy for Papaya Mango.

IDs are namespace identifiers, not signatures, hardware approval or storage grants.
"""
import json
from pathlib import Path
import re
import uuid

REGISTERED_FIRST = 0x70000000
REGISTERED_LAST = 0x7FFFFFFF
DEVELOPMENT_FIRST = 0x80000001
EXAMPLE_LAST = 0x80000009
DEVELOPMENT_LAST = 0xFFFFFFFE
EXAMPLE_NAMES = ("SDKSmoke", "SDKControls", "SDKCV", "SDKMIDI", "SDKAnalog",
                 "SDKRealtime", "SDKGraphics", "SDKCPP", "SDKCPPProbe")
OFFICIAL_NAMES = ("HotToGo", "CandyHearts")
REGISTRY_PATH = Path(__file__).with_name("application_registry.json")

def name_key(name: str) -> str:
    return re.sub(r"[ ._+\-]", "", name).casefold()

RESERVED_NAMES = {name_key(n) for n in EXAMPLE_NAMES + OFFICIAL_NAMES}

def valid_name(name):
    return isinstance(name,str) and re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 ._+\-]{0,30}",name) is not None

def validate_registry(document):
    if not isinstance(document,dict) or set(document)!={"schema","applications"} or type(document["schema"]) is not int or document["schema"]!=1 or not isinstance(document["applications"],list):
        raise ValueError("Unsupported application registry")
    by_id, names = {}, set()
    for entry in document["applications"]:
        if not isinstance(entry,dict) or set(entry)!={"id","name","publisher","status"}:
            raise ValueError("Invalid application registration")
        raw,name,publisher,status=(entry[k] for k in ("id","name","publisher","status"))
        if not isinstance(raw,str) or not re.fullmatch(r"0x[0-9A-F]{8}",raw):
            raise ValueError("Noncanonical registered ID")
        app_id=int(raw,16)
        if not REGISTERED_FIRST<=app_id<=REGISTERED_LAST or app_id in by_id:
            raise ValueError("Duplicate or out-of-range registered ID")
        if not valid_name(name) or name_key(name) in RESERVED_NAMES or name_key(name) in names:
            raise ValueError("Duplicate, reserved or invalid application name")
        if not isinstance(publisher,str) or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 ._+\-]{0,63}",publisher):
            raise ValueError("Invalid publisher identity")
        if status not in ("active","retired"):
            raise ValueError("Invalid application registration status")
        names.add(name_key(name));by_id[app_id]=entry.copy()
    return by_id

def _unique_object(pairs):
    result={}
    for key,value in pairs:
        if key in result:raise ValueError("Duplicate registry JSON key")
        result[key]=value
    return result

def read_registry(path=REGISTRY_PATH):
    try:
        document=json.loads(Path(path).read_text(encoding="utf-8"),object_pairs_hook=_unique_object)
    except (OSError,ValueError) as exc:
        raise ValueError(f"Invalid application registry: {exc}") from exc
    return document

def validate_registry_transition(old,new):
    before,after=validate_registry(old),validate_registry(new)
    for app_id,entry in before.items():
        if app_id not in after:
            raise ValueError("An assigned ID must remain in the registry")
        successor=after[app_id]
        if any(entry[k]!=successor[k] for k in ("name","publisher")):
            raise ValueError("Reassigning identity or publisher is not supported")
        if entry["status"]=="retired" and successor["status"]!="retired":
            raise ValueError("Retired application IDs cannot be reused")
    return after

def validate_development_id(app_id: int, *, allow_examples: bool = False) -> None:
    first = DEVELOPMENT_FIRST if allow_examples else EXAMPLE_LAST + 1
    if type(app_id) is not int or not first <= app_id <= DEVELOPMENT_LAST:
        raise ValueError(f"SDK development application ID must be 0x{first:08X}–0x{DEVELOPMENT_LAST:08X}")

def validate_package_identity(app_id: int, name: str, *, release=False, registry=None) -> None:
    if not valid_name(name):raise ValueError("Invalid application name")
    if REGISTERED_FIRST<=app_id<=REGISTERED_LAST:
        entries=validate_registry(read_registry() if registry is None else registry)
        entry=entries.get(app_id)
        if not entry or entry["status"]!="active" or entry["name"]!=name:
            raise ValueError("Application ID/name is not an active registration")
        return
    if release:
        raise ValueError("Release packaging requires an active registered application ID")
    validate_development_id(app_id, allow_examples=True)
    if app_id <= EXAMPLE_LAST:
        if EXAMPLE_NAMES[app_id - DEVELOPMENT_FIRST] != name:
            raise ValueError("Application ID is reserved for an SDK example")
    elif name_key(name) in RESERVED_NAMES:
        raise ValueError("Application name is reserved for an official app or SDK example")
    else:
        entries=validate_registry(read_registry() if registry is None else registry)
        if any(name_key(e["name"])==name_key(name) for e in entries.values()):
            raise ValueError("Application name is already registered")


def parse_uuid(value):
    """Canonical RFC 9562 UUIDv4; never truncate to a legacy numeric ID."""
    try:
        result = uuid.UUID(str(value))
    except (ValueError, AttributeError, TypeError) as exc:
        raise ValueError("Invalid application UUID") from exc
    if result.version != 4 or result.variant != uuid.RFC_4122:
        raise ValueError("Application identity must use UUIDv4")
    return result

def validate_uuid_identity(value, name):
    if not valid_name(name) or name_key(name) in RESERVED_NAMES:
        raise ValueError("Invalid or reserved application name")
    return str(parse_uuid(value))
