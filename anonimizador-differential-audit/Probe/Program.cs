using System.Data;
using System.Globalization;
using Anonimizador;

// This is a closed synthetic-only fixture. No external records, databases, or keys.
const int count = 1024;
byte[] keyA = Enumerable.Range(0, 32).Select(i => (byte)i).ToArray();
byte[] keyB = Enumerable.Range(32, 32).Select(i => (byte)i).ToArray();

using var a = new AnonymizerBuilder().UseKey(keyA).Build();
using var b = new AnonymizerBuilder().UseKey(keyB).Build();
Console.WriteLine("ANONIMIZADOR-SYNTHETIC-AUDIT-v1");

for (int i = 0; i < count; i++)
{
    string x = Cpf(123400000 + 2*i);
    string y = Cpf(123400001 + 2*i);
    string result = Transform(a, x);
    string neighbor = Transform(a, y);
    string repeat = Transform(a, x);
    string mask = x[..3] + "." + x[3..6] + "." + x[6..9] + "-" + x[9..];
    string normalized = Transform(a, mask).Replace(".", "").Replace("-", "");
    string other = Transform(b, x);
    Console.WriteLine(string.Join("\t", "pair", i.ToString(CultureInfo.InvariantCulture),
        result, neighbor, repeat, normalized, other));
}

foreach (var mode in new[] { UnclassifiedPolicy.Pass, UnclassifiedPolicy.Block })
{
    using var anon = new AnonymizerBuilder().UseKey(keyA).WithUnclassifiedPolicy(mode).Build();
    using var table = new DataTable("SyntheticFixture");
    var document = Cpf(123400000);
    const string mail = "fixture.person@example.invalid";
    string[] names = { "cpf", "IdCpf", "cpf_id", "email", "id_email", "observacao", "IdCliente" };
    object[] values = { document, document, document, mail, mail, "synthetic observation", 42 };
    for (int i = 0; i < names.Length; i++)
        table.Columns.Add(names[i], values[i].GetType());
    table.Rows.Add(values);
    using var raw = table.CreateDataReader();
    var schema = raw.GetSchemaTable() ?? throw new Exception("No schema");
    if (!schema.Columns.Contains("BaseColumnName") ||
        schema.Rows.Cast<DataRow>().Any(r => r.IsNull("BaseColumnName") || string.IsNullOrEmpty(r["BaseColumnName"] as string)))
        throw new Exception("Provider did not report column origin; policy test would be inconclusive");
    using var reader = anon.Wrap(raw);
    if (!reader.Read()) throw new Exception("Missing synthetic row");
    for (int i = 0; i < names.Length; i++)
    {
        object value = reader.GetValue(i);
        string state = value is DBNull ? "blocked" :
            Equals(value, values[i]) ? "unchanged" : "transformed";
        Console.WriteLine(string.Join("\t", "policy", mode.ToString(), names[i], state));
    }
}

static string Transform(Anonymizer a, string value) =>
    a.TryAnonymize(value, PersonalDataTypes.Cpf, out var result)
        ? result : throw new Exception("Synthetic CPF refused");

static string Cpf(int b)
{
    string s = b.ToString("D9", CultureInfo.InvariantCulture);
    foreach (int initial in new[] { 10, 11 })
    {
        int w = initial, sum = 0;
        foreach (char c in s) sum += (c - '0') * w--;
        int r = sum % 11;
        s += (char)('0' + (r < 2 ? 0 : 11-r));
    }
    return s;
}
