# Design and data contract

## Input files

The CLI receives three local TSV files. Blank lines and rows beginning with # are ignored. No headers beyond optional comment lines, no TSV quoting or escaped tabs. Records must contain the exact number of fields. The accepted field character set is printable ASCII (32–126). Files may use LF or CRLF line endings. Identity fields consist of ASCII letters, digits, underscores and hyphens, up to 128 characters.

**Schema**: declare types before relations.

~~~text
type<TAB>TypeName
relation<TAB>relation_id<TAB>SubjectType<TAB>ObjectType<TAB>many|functional
~~~

**Entities**:

~~~text
id<TAB>type<TAB>label<TAB>alias1|alias2
~~~

Alias field may be empty; IDs and labels are implicitly indexed. Alias normalization lowercases ASCII letters and collapses runs of whitespace, dots, hyphens or underscores into single spaces, dropping leading/trailing separators. IDs can be ambiguous after normalization; ambiguous inputs are rejected.

**Claims**:

~~~text
source<TAB>version<TAB>locator<TAB>subject_alias<TAB>relation_id<TAB>object_alias<TAB>confidence
~~~

Confidence is an integer from 0 through 100. Source, version and locator are opaque strings; version order is not inferred. Distinct versions do not overwrite one another. Example fixture values are entirely fictional.

## Formal view

Let a schema consist of entity types T and typed directed relation definitions r: Ts → To, with cardinality either many or functional. The alias index maps normalized strings to **sets** of entity IDs, resolving a mention only when the set has cardinality one.

A canonical edge is the triple (s,r,o). Evidence observations have identity (source,version,locator,s,r,o). If an evidence identity has already been accepted, equal confidence is an exact duplicate and unequal confidence is an inconsistency; the latter is rejected. Input ordering matters for inconsistent duplicate scores. For a given unchanged file, output is deterministic.

Define edge confidence as the maximum provided evidence score, not a probability estimate:

~~~text
score(s, r, o) = max { score(e) | e is an accepted evidence observation for (s,r,o) }
~~~

For a functional relation, let O(s,r) be the set of objects such that (s,r,o) is in the edge set E. If |O(s,r)| > 1, each edge in this group is conflicted. The graph retains all alternatives and their evidence rather than choosing a winner. There is no temporal truth model; historical records with different values can therefore be flagged.

For minimum-confidence threshold q, trusted BFS traverses only (s,r,o) with score(s,r,o) ≥ q and no conflict. The diagnostic flag permits conflicted edges while retaining the confidence threshold. BFS marks each visited vertex once, yielding a shortest path in number of edges; ordered map traversal supplies deterministic tie-breaking. The path is directed and does not imply inverse relationships. Query endpoints are resolved through the same alias index as ingestion.

## Complexity

Let V be number of entities, A total alias entries, R schema relation count, N input claims, P accepted evidence observations and E unique canonical edges. Ignoring bounded string-comparison costs:

- The ordered alias index is built in O(A log A), with ordered per-alias sets to detect ambiguity.
- Per claim: alias resolution and schema lookup, canonical evidence identity insertion and edge lookup require logarithmic map operations. Ingestion is O(N(log A + log R + log N)).
- Functional conflict counting and marking use ordered grouping in O(E log E); evidence sorting costs at most O(P log P).
- Query adjacency construction and BFS use ordered maps and sets, worst-case O((V+E) log V) including index creation, with O(V+E) auxiliary memory. The queue visits each reachable node once; the first visit gives shortest hop distance.
- Export is proportional to the number of entities, evidence observations, relationships and input decisions, including string lengths.

In-memory indexing is deliberate; a file database or persistent graph engine is outside scope.

## Limits and semantics

Each input file is bounded to 32 MiB, 100,000 physical lines, and 16,384 bytes per line. Fields are bounded to 4,096 bytes and each entity may declare up to 64 aliases. The parser stops on fatal schema/entity errors and file limits; malformed claim rows otherwise receive structured rejection decisions. The CLI reports fatal errors on standard error and exits nonzero. A valid query with no route emits a normal JSON result and exits zero. The application has no network transport. Inputs are structured and explicit; there is no natural-language extraction.

The engine does not validate source authenticity, distinguish historical from simultaneously asserted conflicting claims, or perform calibrated probabilistic evidence fusion. It intentionally avoids guessing which claim is true; production extensions would need temporal validity windows, source trust policies, authenticated data sources and resource profiling beyond this prototype.
