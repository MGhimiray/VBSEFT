#!/usr/bin/env python3

import argparse
import getpass
import re
import subprocess
from collections import Counter, defaultdict
from datetime import datetime
from pathlib import Path


# ============================================================
# Configuration
# ============================================================

ERROR_PATTERNS = (
    "function definition is not allowed here",
    "expected '}'",
    "expected unqualified-id",
)

OUTPUT_FILE = Path("jobs_functions_error.txt")


# ============================================================
# Run shell command
# ============================================================

def run_command(args):
    result = subprocess.run(
        args,
        capture_output=True,
        text=True,
        check=False,
    )

    if result.returncode != 0:
        raise RuntimeError(
            f"Command failed: {' '.join(args)}\n"
            f"{result.stderr}"
        )

    return result.stdout


# ============================================================
# Get running jobs
# ============================================================

def get_running_jobs():

    user = getpass.getuser()

    output = run_command([
        "squeue",
        "-h",
        "-u", user,
        "-t", "R",
        "-o", "%i|%j",
    ])

    jobs = []

    for line in output.splitlines():

        parts = line.split("|", 1)

        if len(parts) != 2:
            continue

        job_id, job_name = parts

        jobs.append((
            job_id.strip(),
            job_name.strip(),
        ))

    return jobs


# ============================================================
# Extract SLURM attributes
# ============================================================

def get_attribute(text, key):

    match = re.search(
        rf"(?:^|\s){re.escape(key)}=(\S+)",
        text,
    )

    return match.group(1) if match else None


# ============================================================
# Get job information
# ============================================================

def get_job_info(job_id):

    output = run_command([
        "scontrol",
        "show",
        "job",
        "-o",
        job_id,
    ])

    return {
        "state": get_attribute(output, "JobState"),
        "stderr": get_attribute(output, "StdErr"),
        "start": get_attribute(output, "StartTime"),
    }


# ============================================================
# Check compilation errors
# ============================================================

def check_log(logfile, start_time):

    if not logfile:
        return False

    path = Path(logfile)

    if not path.is_file():
        return False

    # Avoid matching stale logs from older submissions.
    if not start_time or start_time in ("Unknown", "N/A"):
        return False

    try:
        started = datetime.fromisoformat(start_time)
        modification_time = datetime.fromtimestamp(
            path.stat().st_mtime
        )

        if modification_time < started:
            return False

    except (ValueError, OSError):
        return False

    try:
        content = path.read_text(
            errors="replace"
        )
    except OSError:
        return False

    # Require the functions.h file reference
    if "functions.h" not in content:
        return False

    # Require a matching compiler diagnostic
    return any(
        pattern in content
        for pattern in ERROR_PATTERNS
    )


# ============================================================
# Main
# ============================================================

def main():

    parser = argparse.ArgumentParser()

    parser.add_argument(
        "--cancel",
        action="store_true",
        help="Cancel confirmed affected jobs after confirmation",
    )

    args = parser.parse_args()

    jobs = get_running_jobs()

    print(f"\nRunning jobs found: {len(jobs)}")

    confirmed = []
    skipped = []
    log_to_jobs = defaultdict(list)

    # First obtain job metadata.
    for index, (job_id, job_name) in enumerate(jobs, 1):

        try:
            info = get_job_info(job_id)
        except RuntimeError as error:
            skipped.append((job_id, str(error)))
            continue

        if info["state"] != "RUNNING":
            continue

        logfile = info["stderr"]

        if logfile:
            log_to_jobs[logfile].append(job_id)

        confirmed.append((
            job_id,
            job_name,
            info,
        ))

        if index % 50 == 0:
            print(f"Checked metadata for {index}/{len(jobs)} jobs")

    # Avoid treating a shared error log as proof for
    # several distinct jobs.
    unique_logs = {
        path
        for path, ids in log_to_jobs.items()
        if len(ids) == 1
    }

    affected = []

    for job_id, job_name, info in confirmed:

        logfile = info["stderr"]

        if logfile not in unique_logs:
            skipped.append((
                job_id,
                "Missing or shared stderr path",
            ))
            continue

        if check_log(logfile, info["start"]):

            affected.append((
                job_id,
                job_name,
                logfile,
            ))

    # Save confirmed job IDs.
    with OUTPUT_FILE.open("w") as output:

        for job_id, _, _ in affected:
            output.write(job_id + "\n")

    print("\n" + "=" * 65)
    print("CONFIRMED FUNCTIONS.H COMPILATION ERRORS")
    print("=" * 65)

    for job_id, job_name, logfile in affected:

        print(
            f"{job_id:12} {job_name:35} {logfile}"
        )

    print("\n" + "=" * 65)

    print(f"Running jobs checked: {len(jobs)}")
    print(f"Confirmed affected:   {len(affected)}")
    print(f"Skipped/uncertain:    {len(skipped)}")

    counts = Counter(
        name for _, name, _ in affected
    )

    if counts:
        print("\nAffected jobs by name:")

        for name, count in counts.most_common():
            print(f"  {name}: {count}")

    print(
        f"\nConfirmed job IDs saved to: {OUTPUT_FILE}"
    )

    if skipped:
        print(
            "\nSome jobs could not be classified safely."
            " They will NOT be cancelled."
        )

    # ========================================================
    # Optional cancellation
    # ========================================================

    if not args.cancel:
        print("\nDRY RUN: No jobs cancelled.")
        print(
            "To cancel confirmed jobs, run:\n"
            "python3 check_stuck_jobs.py --cancel"
        )
        return

    if not affected:
        print("\nNo confirmed jobs to cancel.")
        return

    answer = input(
        f"\nCancel {len(affected)} confirmed jobs? "
        "Type YES to continue: "
    )

    if answer != "YES":
        print("Cancellation aborted.")
        return

    cancelled = 0

    for job_id, _, _ in affected:

        try:
            # Recheck that the job is still running.
            info = get_job_info(job_id)

            if info["state"] != "RUNNING":
                continue

            run_command([
                "scancel",
                job_id,
            ])

            cancelled += 1

        except RuntimeError as error:
            print(f"Could not cancel {job_id}: {error}")

    print(
        f"\nSuccessfully requested cancellation "
        f"of {cancelled} jobs."
    )


if __name__ == "__main__":
    main()
