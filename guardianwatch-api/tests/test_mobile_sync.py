"""Mobile queue regressions using the API's authenticated test client."""
from uuid import uuid4


async def test_lost_response_retry(client, auth_headers, now):
    row = {"id": str(uuid4()), "heart_rate": 72, "recorded_at": now.isoformat()}
    for inserted in (1, 0):
        result = await client.post("/readings", json={"records": [row]}, headers=auth_headers)
        assert result.status_code == 201
        assert result.json()["accepted"] == inserted
        assert result.json()["acknowledged"] == 1

    another = dict(row, id=str(uuid4()))
    result = await client.post("/readings", json={"records": [row, another]}, headers=auth_headers)
    assert result.status_code == 201
    assert result.json()["accepted"] == 1
    assert result.json()["acknowledged"] == 2


async def test_wrong_account_rejects_whole_batch(client, auth_headers, now):
    row = {"heart_rate": 72, "recorded_at": now.isoformat()}
    result = await client.post(
        "/readings", headers=auth_headers,
        json={"records": [row, dict(row, user_id=str(uuid4()))]},
    )
    assert result.status_code == 403
